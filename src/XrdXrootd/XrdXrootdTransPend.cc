/******************************************************************************/
/*                                                                            */
/*                    X r d X r o o t d B r i d g e . h h                     */
/*                                                                            */
/* (c) 2012 by the Board of Trustees of the Leland Stanford, Jr., University  */
/*                            All Rights Reserved                             */
/*   Produced by Andrew Hanushevsky for Stanford University under contract    */
/*              DE-AC02-76-SFO0515 with the Department of Energy              */
/*                                                                            */
/* This file is part of the XRootD software suite.                            */
/*                                                                            */
/* XRootD is free software: you can redistribute it and/or modify it under    */
/* the terms of the GNU Lesser General Public License as published by the     */
/* Free Software Foundation, either version 3 of the License, or (at your     */
/* option) any later version.                                                 */
/*                                                                            */
/* XRootD is distributed in the hope that it will be useful, but WITHOUT      */
/* ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or      */
/* FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Lesser General Public       */
/* License for more details.                                                  */
/*                                                                            */
/* You should have received a copy of the GNU Lesser General Public License   */
/* along with XRootD in a file called COPYING.LESSER (LGPL license) and file  */
/* COPYING (GPL license).  If not, see <http://www.gnu.org/licenses/>.        */
/*                                                                            */
/* The copyright holder's institutional names and contributor's names may not */
/* be used to endorse or promote products derived from this software without  */
/* specific prior written permission of the institution or contributor.       */
/******************************************************************************/

#include <cerrno>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>

#include "Xrd/XrdLink.hh"
#include "XrdXrootd/XrdXrootdTransit.hh"
#include "XrdXrootd/XrdXrootdTransPend.hh"

/******************************************************************************/
/*                        S t a t i c   M e m b e r s                         */
/******************************************************************************/

XrdSysMutex         XrdXrootdTransPend::myMutex;

XrdXrootdTransPend *XrdXrootdTransPend::rqstQ = 0;

bool                XrdXrootdTransPend::watched = false;

/******************************************************************************/
/*                       L o c a l   F u n c t i o n s                        */
/******************************************************************************/

namespace
{
// Check if the peer closed the connection. The link of a pending request is
// disabled, so the poller doesn't tell us. This never blocks and leaves any
// data (e.g. a pipelined request) in the socket.
//
bool Disconnected(int fd)
{
   struct pollfd pfd = {fd, POLLIN, 0};
   ssize_t rlen;
   char    c;

   if (fd < 0) return false;

#ifdef POLLRDHUP
   pfd.events |= POLLRDHUP;
#endif

   if (poll(&pfd, 1, 0) <= 0) return false;

#ifdef POLLRDHUP
   if (pfd.revents & POLLRDHUP) return true;
#endif
   if (pfd.revents & (POLLERR | POLLHUP)) return true;
   if (!(pfd.revents & POLLIN)) return false;

   rlen = recv(fd, &c, 1, MSG_PEEK | MSG_DONTWAIT);
   return !rlen || (rlen < 0 && (errno == ECONNRESET || errno == ETIMEDOUT));
}
}

/******************************************************************************/
/*                                 C l e a r                                  */
/******************************************************************************/
  
void XrdXrootdTransPend::Clear(XrdXrootdTransit *trP)
{
   XrdXrootdTransPend *tpP, *tpN, *tpX;

// Lock this operations
//
   myMutex.Lock();

// Run through the queue deleting all elements owned by the transit object
//
   tpP = 0; tpN = rqstQ;
   while(tpN)
        {if (tpN->bridge == trP)
            {if (tpP) tpP->next = tpN->next;
                else  rqstQ     = tpN->next;
             tpX = tpN; tpN = tpN->next; delete tpX;
            } else {
             tpP = tpN; tpN = tpN->next;
           }
        }

// All done
//
   myMutex.UnLock();
}

/******************************************************************************/
/*                               E x p i r e d                                */
/******************************************************************************/

XrdXrootdTransPend *XrdXrootdTransPend::Expired(bool &more)
{
   XrdXrootdTransPend *expQ = 0, *tpN, **tpP = &rqstQ;
   time_t now = time(0);

// Lock this operation. A request is in the queue only while its link is
// disabled and thus open, so it is safe to refer to the link here.
//
   XrdSysMutexHelper mHelp(myMutex);

// Move each request that is not worth waiting for to the returned list
//
   while((tpN = *tpP))
        {tpN->isGone = Disconnected(tpN->link->FDnum());
         if (tpN->isGone || now >= tpN->expires)
            {*tpP = tpN->next;
             tpN->next = expQ; expQ = tpN;
            } else tpP = &(tpN->next);
        }

// Tell the caller whether there is anything left to watch
//
   more = watched = (rqstQ != 0);
   return expQ;
}

/******************************************************************************/
/*                                 Q u e u e                                  */
/******************************************************************************/

bool XrdXrootdTransPend::Queue()
{
   bool startWatch;

// Now place it on out pending queue
//
   myMutex.Lock();
   next = rqstQ; rqstQ = this;
   startWatch = !watched;
   watched = true;
   myMutex.UnLock();
   return startWatch;
}
  
/******************************************************************************/
/*                                R e m o v e                                 */
/******************************************************************************/
  
XrdXrootdTransPend *XrdXrootdTransPend::Remove(XrdLink *lP, short sid)
{
   XrdXrootdTransPend *tpP, *tpN;

// Lock this operations
//
   myMutex.Lock();

// Run through the queue and remove matching element
//
   tpP = 0; tpN = rqstQ;
   while(tpN)
        {if (tpN->link == lP && tpN->Pend.theSid == sid)
            {if (tpP) tpP->next = tpN->next;
                else  rqstQ     = tpN->next;
             break;
            } else {
             tpP = tpN; tpN = tpN->next;
           }
        }

// All done
//
   myMutex.UnLock();
   return tpN;
}

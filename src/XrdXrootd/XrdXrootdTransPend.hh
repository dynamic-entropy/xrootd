#ifndef __XRDXROOTDTRANSPEND_HH_
#define __XRDXROOTDTRANSPEND_HH_
/******************************************************************************/
/*                                                                            */
/*                 X r d X r o o t d T r a n s P e n d . h h                  */
/*                                                                            */
/* (c) 2013 by the Board of Trustees of the Leland Stanford, Jr., University  */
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

#include <cstdlib>
#include <cstring>
#include <ctime>

#include "XProtocol/XProtocol.hh"
#include "XrdSys/XrdSysPthread.hh"

class XrdLink;
class XrdXrootdTransit;

class XrdXrootdTransPend
{public:

XrdXrootdTransPend        *next;
XrdLink                   *link;
XrdXrootdTransit          *bridge;
time_t                     expires;  // When to stop waiting for the response
bool                       isGone;   // Set by Expired(): client disconnected
union {ClientRequest       Request;
       short               theSid;
      }                    Pend;

static void                Clear(XrdXrootdTransit *trP);

// Remove all requests that should no longer wait for a response, either because
// the client disconnected (isGone is set) or because the time limit passed. The
// caller becomes responsible for the returned list of requests. When more is
// set to false, the caller must stop calling until Queue() returns true.
//
static XrdXrootdTransPend *Expired(bool &more);

// Queue the request. When true is returned, the caller must arrange for
// periodic calls of Expired().
//
       bool                Queue();

static XrdXrootdTransPend *Remove(XrdLink *lP, short sid);

       XrdXrootdTransPend(XrdLink                   *lkP,
                          XrdXrootdTransit          *brP,
                          ClientRequest             *rqP,
                          int                        maxWait)
                         : next(0), link(lkP), bridge(brP),
                           expires(time(0)+maxWait), isGone(false)
                          {memcpy(&Pend.Request, rqP, sizeof(Pend.Request));}

      ~XrdXrootdTransPend() {}

private:
static XrdSysMutex         myMutex;
static XrdXrootdTransPend *rqstQ;
static bool                watched; // Expired() is being called periodically
};
#endif

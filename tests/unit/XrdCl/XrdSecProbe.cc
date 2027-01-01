//------------------------------------------------------------------------------
// Security protocol "probe" for the unit tests of the client. It sends fixed
// credentials and counts its objects, and it aborts the process when the
// client deletes an object after the exit handlers of the plug-in.
//------------------------------------------------------------------------------

#include "XrdSec/XrdSecInterface.hh"
#include "XrdVersion.hh"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C"
{
  std::atomic<int> XrdSecProbeCreated( 0 );
  std::atomic<int> XrdSecProbeDeleted( 0 );
}

namespace
{
  bool unloaded = false;

  struct UnloadMark
  {
    ~UnloadMark() { unloaded = true; }
  } unloadMark;

  class ProtocolProbe : public XrdSecProtocol
  {
    public:
      ProtocolProbe() : XrdSecProtocol( "probe" ) { XrdSecProbeCreated++; }

      int Authenticate( XrdSecCredentials *, XrdSecParameters **,
                        XrdOucErrInfo * ) override { return -1; }

      XrdSecCredentials *getCredentials( XrdSecParameters *,
                                         XrdOucErrInfo * ) override
      {
        return new XrdSecCredentials( strdup( "probe" ), 6 );
      }

      void Delete() override
      {
        if( unloaded )
        {
          fprintf( stderr, "the client deleted the protocol after its unload\n" );
          abort();
        }
        XrdSecProbeDeleted++;
        delete this;
      }

    private:
      ~ProtocolProbe() {}
  };
}

XrdVERSIONINFO( XrdSecProtocolprobeObject, secprobe );

extern "C"
{
  char *XrdSecProtocolprobeInit( const char, const char *, XrdOucErrInfo * )
  {
    return const_cast<char*>( "" );
  }

  XrdSecProtocol *XrdSecProtocolprobeObject( const char, const char *,
                                             XrdNetAddrInfo &, const char *,
                                             XrdOucErrInfo * )
  {
    return new ProtocolProbe();
  }
}

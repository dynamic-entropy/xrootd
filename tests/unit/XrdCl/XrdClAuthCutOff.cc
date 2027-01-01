//------------------------------------------------------------------------------
// The state of an authentication, when the connection ends in the middle of
// the login. The server of the test asks for the protocol of the plug-in in
// XrdSecProbe.cc, which counts its objects.
//------------------------------------------------------------------------------

#include <gtest/gtest.h>

#include "Utils.hh"
#include "XProtocol/XProtocol.hh"
#include "XrdCl/XrdClDefaultEnv.hh"
#include "XrdCl/XrdClFileSystem.hh"

#include <arpa/inet.h>
#include <dlfcn.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace
{
  //----------------------------------------------------------------------------
  // Server that accepts the login and asks for an authentication. It then
  // either closes the connection at the first credentials, or keeps it open
  // without an answer.
  //----------------------------------------------------------------------------
  class CutOffServer
  {
    public:
      enum Action { Close, Stall };

      explicit CutOffServer( Action action ):
        action( action ), done( false ), logins( 0 ), port( 0 )
      {
        lsock = socket( AF_INET, SOCK_STREAM, 0 );
        sockaddr_in addr{};
        addr.sin_family      = AF_INET;
        addr.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
        socklen_t len = sizeof( addr );
        if( bind( lsock, (sockaddr*)&addr, len ) == 0 && listen( lsock, 8 ) == 0 &&
            getsockname( lsock, (sockaddr*)&addr, &len ) == 0 )
          port = ntohs( addr.sin_port );
        thread = std::thread( &CutOffServer::Run, this );
      }

      ~CutOffServer()
      {
        done = true;
        thread.join();
        close( lsock );
      }

      int GetPort() const { return port; }

      // The number of logins which sent their credentials
      int GetLogins() const { return logins; }

    private:
      void Run()
      {
        while( !done )
        {
          pollfd pfd{ lsock, POLLIN, 0 };
          if( poll( &pfd, 1, 100 ) <= 0 )
            continue;
          int fd = accept( lsock, nullptr, nullptr );
          if( fd < 0 )
            continue;
          if( Login( fd ) )
            logins++;
          // A stalled connection stays open until the end of the process
          if( action == Close )
            close( fd );
        }
      }

      static bool ReadRequest( int fd, ClientRequestHdr &hdr )
      {
        if( XrdClTests::Utils::Read( fd, &hdr, sizeof( hdr ) ) != (ssize_t)sizeof( hdr ) )
          return false;
        std::vector<char> body( ntohl( hdr.dlen ) );
        return body.empty() ||
          XrdClTests::Utils::Read( fd, body.data(), body.size() ) == (ssize_t)body.size();
      }

      static void Respond( int fd, const ClientRequestHdr &req, const std::string &body )
      {
        ServerResponseHeader hdr{};
        memcpy( hdr.streamid, req.streamid, 2 );
        hdr.status = htons( kXR_ok );
        hdr.dlen   = htonl( body.size() );
        XrdClTests::Utils::Write( fd, &hdr, sizeof( hdr ) );
        XrdClTests::Utils::Write( fd, body.data(), body.size() );
      }

      // @return true when the client sent its credentials
      static bool Login( int fd )
      {
        char hs[20];
        if( XrdClTests::Utils::Read( fd, hs, sizeof( hs ) ) != (ssize_t)sizeof( hs ) )
          return false;

        uint32_t info[] = { htonl( kXR_PROTOCOLVERSION ), htonl( kXR_isServer ) };
        uint32_t hsInfo[] = { htonl( kXR_PROTOCOLVERSION ), htonl( kXR_DataServer ) };

        ClientRequestHdr req{};
        Respond( fd, req, std::string( (char*)hsInfo, sizeof( hsInfo ) ) );

        if( !ReadRequest( fd, req ) )
          return false;
        Respond( fd, req, std::string( (char*)info, sizeof( info ) ) );

        if( !ReadRequest( fd, req ) )
          return false;
        Respond( fd, req, std::string( 16, 's' ) + "&P=probe" );

        return ReadRequest( fd, req ) && ntohs( req.requestid ) == kXR_auth;
      }

      Action            action;
      std::atomic<bool> done;
      std::atomic<int>  logins;
      int               lsock;
      int               port;
      std::thread       thread;
  };

  XrdCl::XRootDStatus Ping( const CutOffServer &server )
  {
    XrdCl::Env *env = XrdCl::DefaultEnv::GetEnv();
    env->PutInt( "ConnectionRetry", 1 );
    env->PutInt( "ConnectionWindow", 30 );
    env->PutInt( "StreamErrorWindow", 0 );

    XrdCl::FileSystem fs( "root://127.0.0.1:" + std::to_string( server.GetPort() ) + "/" );
    return fs.Ping( 2 );
  }

  // A counter of the plug-in, which the client loaded
  int GetCounter( const char *name )
  {
    void *lib = dlopen( PROBE_LIBRARY, RTLD_LAZY | RTLD_NOLOAD );
    if( !lib )
      return -1;
    auto *counter = static_cast<std::atomic<int>*>( dlsym( lib, name ) );
    int value = counter ? counter->load() : -1;
    dlclose( lib );
    return value;
  }

  template<typename Condition>
  bool WaitFor( Condition condition )
  {
    for( int i = 0; i < 100 && !condition(); ++i )
      std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
    return condition();
  }
}

//------------------------------------------------------------------------------
// The client deleted the protocol object only after a login with signed
// requests. Each cut-off login leaked it, for gsi with the whole handshake.
//------------------------------------------------------------------------------
TEST( AuthCutOffTest, DeletesTheProtocolWhenTheServerClosesTheConnection )
{
  setenv( "XrdSecPROTOCOL", "probe", 1 );
  CutOffServer server( CutOffServer::Close );
  ASSERT_NE( server.GetPort(), 0 );
  ASSERT_FALSE( Ping( server ).IsOK() );
  ASSERT_GT( GetCounter( "XrdSecProbeCreated" ), 0 );

  WaitFor( [] { return GetCounter( "XrdSecProbeDeleted" ) ==
                       GetCounter( "XrdSecProbeCreated" ); } );
  EXPECT_EQ( GetCounter( "XrdSecProbeDeleted" ), GetCounter( "XrdSecProbeCreated" ) );
}

//------------------------------------------------------------------------------
// The client closes its connections after the exit handlers of the security
// plug-in. The plug-in aborts the process if the client then still uses it.
//------------------------------------------------------------------------------
TEST( AuthCutOffTest, KeepsTheProtocolWhenTheProcessExitsDuringTheLogin )
{
  setenv( "XrdSecPROTOCOL", "probe", 1 );
  EXPECT_EXIT(
    {
      CutOffServer server( CutOffServer::Stall );
      std::thread( [&server] { Ping( server ); } ).detach();
      if( !WaitFor( [&server] { return server.GetLogins() > 0; } ) )
        _exit( 2 );
      exit( 0 );
    },
    testing::ExitedWithCode( 0 ), "" );
}

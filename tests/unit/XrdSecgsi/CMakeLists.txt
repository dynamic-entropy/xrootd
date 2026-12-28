# The handshake variables need the static members of the provider, which is a
# plug-in module, so the test compiles its source directly.

add_unit_tests(
  SOURCES
    XrdSecgsiHSVars.cc
    XrdSecgsiRtag.cc
    ${PROJECT_SOURCE_DIR}/src/XrdSecgsi/XrdSecProtocolgsi.cc
  LIBRARIES
    XrdCrypto
    XrdUtils
)

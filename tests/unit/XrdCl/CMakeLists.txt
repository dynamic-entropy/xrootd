# A security protocol for the tests, which the client loads as a plug-in
set(XrdSecprobe XrdSecprobe-${PLUGIN_VERSION})
add_library(${XrdSecprobe} MODULE XrdSecProbe.cc)
target_link_libraries(${XrdSecprobe} PRIVATE XrdUtils)

add_unit_tests(
  SOURCES
    XrdClAuthCutOff.cc
    XrdClChannelTick.cc
    XrdClEnv.cc
    XrdClJobManager.cc
    XrdClLocalFileHandler.cc
    XrdClPlugInManager.cc
    XrdClProtocolResp.cc
    XrdClRestricted.cc
    XrdClTPFallBackCopyJob.cc
    XrdClURL.cc
    XrdClUtils.cc
    XrdClXRootDResponses.cc
  LIBRARIES
    XrdCl
    XrdTestUtils
    ${CMAKE_DL_LIBS}
  DEFINITIONS
    PROBE_LIBRARY="$<TARGET_FILE:${XrdSecprobe}>"
  # The tests load the recorder plug-in from their config files
  DEPENDENCIES
    XrdClRecorder-${PLUGIN_VERSION}
    ${XrdSecprobe}
  # The client finds the security plug-ins in the path of the dynamic loader
  PROPERTIES
    ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_LIBRARY_OUTPUT_DIRECTORY};DYLD_LIBRARY_PATH=${CMAKE_LIBRARY_OUTPUT_DIRECTORY}"
)

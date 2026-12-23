
# Conformance tests for ReactRTCPP; the exe runs on ReactOS and on Windows
file(GLOB RTCPP_TEST_SOURCE CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_executable(rtcpptest ${RTCPP_TEST_SOURCE})
set_module_type(rtcpptest win32cui)
reactrtcpp_target(rtcpptest)
add_importlibs(rtcpptest msvcrt kernel32 ntdll)
add_cd_file(TARGET rtcpptest DESTINATION reactos/bin FOR all)

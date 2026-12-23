
# Conformance tests for ReactRTCPP; the exe runs on ReactOS and on Windows
if(NOT MSVC)
    include(CheckCXXSourceCompiles)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    check_cxx_source_compiles("
        #include <format>
        #include <ranges>
        #include <thread>
        int main()
        {
            std::jthread thread;
            return std::format(\"{}\", thread.joinable()).empty();
        }" HAVE_RTCPPTEST_CXX20)
    if(NOT HAVE_RTCPPTEST_CXX20)
        message(STATUS "Skipping rtcpptest because the C++20 library is incomplete")
        return()
    endif()
endif()

file(GLOB RTCPP_TEST_SOURCE CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_executable(rtcpptest ${RTCPP_TEST_SOURCE})
set_module_type(rtcpptest win32cui)
reactrtcpp_target(rtcpptest)
add_importlibs(rtcpptest msvcrt kernel32 ntdll)
add_cd_file(TARGET rtcpptest DESTINATION reactos/bin FOR all)

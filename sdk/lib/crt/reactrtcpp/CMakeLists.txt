
# ReactRTCPP: a C++20 standard library any module can link. MSVC builds use these headers and
# sources; GCC builds already have libstdc++ through cppstl, so the target just forwards to it.

# The library uses the Vista and Windows 8 APIs (SRW locks, condition variables, WaitOnAddress)
remove_definitions(-D_WIN32_WINNT=0x502 -DWINVER=0x502)
add_definitions(-D_WIN32_WINNT=0x602 -DWINVER=0x602)

if(MSVC)
    file(GLOB SOURCE CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)

    add_library(reactrtcpp STATIC ${SOURCE})
    set_target_properties(reactrtcpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
    set_target_cpp_properties(reactrtcpp WITH_EXCEPTIONS WITH_RTTI)
    target_include_directories(reactrtcpp PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/include>")
    target_link_libraries(reactrtcpp INTERFACE cpprt)
    add_dependencies(reactrtcpp psdk)
else()
    add_library(reactrtcpp INTERFACE)
    target_link_libraries(reactrtcpp INTERFACE cppstl)
endif()

# Builds _target as C++20 against ReactRTCPP. Call it before add_importlibs, so the library's
# operator new comes ahead of msvcrt's on the link line.
function(reactrtcpp_target _target)
    set_target_properties(${_target} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
    set_target_cpp_properties(${_target} WITH_EXCEPTIONS WITH_RTTI)
    target_link_libraries(${_target} reactrtcpp)
    if(NOT MSVC)
        # RosBE enables standard headers for direct users of cppstl.
        target_link_libraries(${_target} cppstl)
    endif()
endfunction()

# The test program needs the Windows 7 lock functions
if(DLL_EXPORT_VERSION GREATER_EQUAL 0x601)
    add_subdirectory(test)
endif()

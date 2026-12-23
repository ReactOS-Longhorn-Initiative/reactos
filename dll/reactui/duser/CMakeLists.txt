spec2def(duser.dll duser.spec ADD_IMPORTLIB)

list(APPEND SOURCE
    Child.cpp
    classes.cpp
    duser.cpp
    gadget.cpp
    messages.cpp
    RootGadget.cpp
    stdcolor.cpp
    transition.cpp
    wndproc.cpp)

add_library(duser MODULE
    ${SOURCE}
    duser.rc
    ${CMAKE_CURRENT_BINARY_DIR}/duser_stubs.c
    ${CMAKE_CURRENT_BINARY_DIR}/duser.def)

reactui_target(duser)
target_include_directories(duser PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(duser PRIVATE DUSER_EXPORTS _HAS_STD_BYTE=0)
set_module_type(duser win32dll)
set_target_cpp_properties(duser WITH_EXCEPTIONS)
target_link_libraries(duser cppstl uuid)
add_importlibs(duser gdiplus d3d11 user32 gdi32 ole32 msvcrt kernel32 ntdll)

# Hosts without a redirection surface present through DirectComposition when dcomp is built
if(TARGET dcomp)
    target_compile_definitions(duser PRIVATE ROSUI_HAVE_DCOMP)
    add_importlibs(duser dcomp)
endif()

add_dependencies(duser psdk d3d_idl_headers)
add_cd_file(TARGET duser DESTINATION reactos/system32 FOR all)

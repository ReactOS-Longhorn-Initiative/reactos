
remove_definitions(-D_WIN32_WINNT=0x502 -DWINVER=0x502)
add_definitions(-D_WIN32_WINNT=0x601 -DWINVER=0x601)

spec2def(explorerframe.dll explorerframe.spec ADD_IMPORTLIB)

list(APPEND SOURCE
    classfactory.cpp
    dllmain.cpp
    dockpropertybag.cpp
    folderwindowhost.cpp
    guids.cpp
    stubs.cpp)

add_library(explorerframe MODULE
    ${SOURCE}
    explorerframe.rc
    ${CMAKE_CURRENT_BINARY_DIR}/explorerframe.def)

set_module_type(explorerframe win32dll UNICODE)
target_link_libraries(explorerframe cppstl uuid)
add_importlibs(explorerframe msvcrt kernel32 ntdll)
add_dependencies(explorerframe psdk)
add_cd_file(TARGET explorerframe DESTINATION reactos/system32 FOR all)

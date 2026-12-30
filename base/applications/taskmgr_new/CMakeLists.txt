include(${REACTOS_SOURCE_DIR}/dll/reactui/target.cmake)

remove_definitions(-D_WIN32_WINNT=0x502)
add_definitions(-D_WIN32_WINNT=0x602)

list(APPEND SOURCE
    controls.cpp
    kevents.cpp
    main.cpp
    sysinfo.cpp)

file(GLOB taskmgr_new_rc_deps ${CMAKE_CURRENT_SOURCE_DIR}/lang/*.rc)
list(APPEND taskmgr_new_rc_deps
    ${CMAKE_CURRENT_SOURCE_DIR}/taskmgr.xml
    ${CMAKE_CURRENT_SOURCE_DIR}/../taskmgr/res/taskmgr.ico)
add_rc_deps(taskmgr.rc "${taskmgr_new_rc_deps}")

add_executable(taskmgr_new ${SOURCE} taskmgr.rc)
reactui_target(taskmgr_new)
set_module_type(taskmgr_new win32gui UNICODE)
target_link_libraries(taskmgr_new cppstl uuid)
add_importlibs(taskmgr_new dui70 duser advapi32 shell32 version ole32 user32 gdi32 msvcrt kernel32 ntdll)
add_cd_file(TARGET taskmgr_new DESTINATION reactos/system32 FOR all)

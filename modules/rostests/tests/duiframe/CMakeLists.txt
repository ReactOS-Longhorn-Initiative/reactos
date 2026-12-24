remove_definitions(-D_WIN32_WINNT=0x502)
add_definitions(-D_WIN32_WINNT=0x602)
set(REACTUI_INCLUDE_DIR ${REACTOS_SOURCE_DIR}/dll/reactui/include)

add_rc_deps(duiframe.rc "${CMAKE_CURRENT_SOURCE_DIR}/duiframe.xml;${CMAKE_CURRENT_SOURCE_DIR}/duiframe.manifest")
add_executable(duiframe main.cpp browser.cpp pane.cpp duiframe.rc)
reactui_target(duiframe)
set_module_type(duiframe win32gui UNICODE)
target_link_libraries(duiframe cppstl uuid atl_classes)
add_importlibs(duiframe dui70 shell32 shlwapi comctl32 comdlg32 ole32 user32 gdi32 msvcrt kernel32)
add_rostests_file(TARGET duiframe)
add_rostests_file(FILE ${CMAKE_CURRENT_SOURCE_DIR}/duiframe.xml)

# Windows needs the ReactUI DLLs built with the same C++ compiler as the host.
set(bundle ${CMAKE_CURRENT_BINARY_DIR}/portable)
add_custom_target(duiframe_portable
    COMMAND ${CMAKE_COMMAND} -E make_directory ${bundle}
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:duiframe> $<TARGET_FILE:dui70> $<TARGET_FILE:duser>
        ${CMAKE_CURRENT_SOURCE_DIR}/duiframe.xml ${bundle}
    DEPENDS duiframe dui70 duser
    VERBATIM)

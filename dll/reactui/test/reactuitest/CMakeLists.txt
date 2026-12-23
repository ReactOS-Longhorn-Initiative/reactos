add_rc_deps(reactuitest.rc ${CMAKE_CURRENT_SOURCE_DIR}/dui.xml)

add_executable(reactuitest main.cpp reactuitest.rc)
reactui_target(reactuitest)
set_module_type(reactuitest win32cui)
target_link_libraries(reactuitest cppstl)
add_importlibs(reactuitest dui70 ole32 user32 gdi32 msvcrt kernel32)
add_cd_file(TARGET reactuitest DESTINATION reactos/bin FOR all)

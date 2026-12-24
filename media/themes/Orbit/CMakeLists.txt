add_cd_file(FILE ${CMAKE_CURRENT_SOURCE_DIR}/Orbit.bmp DESTINATION reactos/Web/Wallpaper FOR all)
add_cd_file(FILE ${CMAKE_CURRENT_SOURCE_DIR}/Reactive-LICENSE.txt DESTINATION reactos/Resources/Themes/Orbit FOR all)

file(GLOB_RECURSE ORBIT_SHELLSTYLE_DEPS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shell/res/*)
list(APPEND ORBIT_SHELLSTYLE_DEPS ${CMAKE_CURRENT_SOURCE_DIR}/shell/resource.h)
add_rc_deps(shell/shellstyle.rc ${ORBIT_SHELLSTYLE_DEPS})
add_library(shellstyle_orbit MODULE shell/shellstyle.rc)
set_target_properties(shellstyle_orbit PROPERTIES OUTPUT_NAME ShellStyle)
add_dependencies(shellstyle_orbit psdk)
set_module_type(shellstyle_orbit win32dll UNICODE ENTRYPOINT 0)
add_cd_file(TARGET shellstyle_orbit DESTINATION reactos/Resources/Themes/Orbit/Shell/NormalColor FOR all)

add_subdirectory(orbit.msstyles)

remove_definitions(-D_WIN32_WINNT=0x502 -DWINVER=0x502)
add_definitions(-D_WIN32_WINNT=0x601 -DWINVER=0x601)

list(APPEND SOURCE
    frame.cpp
    guids.cpp
    modernframe.cpp
    tree.cpp)

add_rc_deps(modernframe.rc ${CMAKE_CURRENT_SOURCE_DIR}/lang/en-US.rc)
add_executable(modernframe ${SOURCE} modernframe.rc)
set_module_type(modernframe win32gui UNICODE)
target_link_libraries(modernframe uuid cpprt)
add_importlibs(modernframe shell32 shlwapi ole32 user32 msvcrt kernel32)
add_dependencies(modernframe psdk)
add_cd_file(TARGET modernframe DESTINATION reactos FOR all)

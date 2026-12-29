
add_executable(etwlog etwlog.c etwlog.rc)
set_module_type(etwlog win32cui UNICODE)
target_link_libraries(etwlog conutils)
add_importlibs(etwlog advapi32 user32 rpcrt4 msvcrt kernel32)
add_cd_file(TARGET etwlog DESTINATION reactos/system32 FOR all)

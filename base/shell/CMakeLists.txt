
add_subdirectory(cmd)
add_subdirectory(explorer)
add_subdirectory(filebrowser)
add_subdirectory(progman)
add_subdirectory(rshell)

if(DLL_EXPORT_VERSION GREATER_EQUAL 0x600)
    add_subdirectory(modernframe)
endif()

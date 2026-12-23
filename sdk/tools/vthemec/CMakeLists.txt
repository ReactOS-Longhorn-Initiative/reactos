
add_host_tool(vthemec
    atlas.c
    check.c
    compile.c
    decompile.c
    image.c
    main.c
    module.c
    names.c
    pewrite.c
    preproc.c
    project.c
    projwrite.c
    rcwrite.c
    resource.c
    style.c
    tables.c
    util.c
    value.c
    xml.c
    xpstyle.c)
target_compile_definitions(vthemec PRIVATE DEFAULT_MACHINE="${ARCH}")
target_link_libraries(vthemec PRIVATE host_includes zlibhost)

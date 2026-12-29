
list(APPEND SOURCE
    eval.c
    wmi.c
    wmiacpi.c
    wmiacpi.h)

add_library(wmiacpi MODULE ${SOURCE} wmiacpi.rc)
set_module_type(wmiacpi kernelmodedriver)
target_link_libraries(wmiacpi wdmguid)
add_importlibs(wmiacpi wmilib ntoskrnl hal)
add_cd_file(TARGET wmiacpi DESTINATION reactos/system32/drivers FOR all)

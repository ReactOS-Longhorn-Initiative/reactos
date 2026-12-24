
function(add_vtheme xml_name subdir_name msstyles_name)
    set(style "${CMAKE_CURRENT_BINARY_DIR}/${msstyles_name}")
    file(GLOB_RECURSE inputs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.xml" "${CMAKE_CURRENT_SOURCE_DIR}/images/*")

    add_custom_command(
        OUTPUT "${style}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}"
        COMMAND native-vthemec compile "${CMAKE_CURRENT_SOURCE_DIR}/${xml_name}" -o "${style}" -m ${ARCH}
        COMMAND native-vthemec check "${style}"
        DEPENDS native-vthemec ${inputs}
        VERBATIM)
    add_custom_target(vtheme_${msstyles_name} ALL DEPENDS "${style}")
    add_cd_file(TARGET vtheme_${msstyles_name} FILE "${style}" DESTINATION reactos/Resources/Themes/${subdir_name} FOR all)
endfunction()

#add_vtheme("${CMAKE_CURRENT_SOURCE_DIR}" Orbit)
#add_subdirectory(Orbit)

# Legacy styles use resource scripts and INI files.
# Blackshade is just a placeholder for now.
# add_subdirectory(Blackshade)
add_subdirectory(Lautus)
add_subdirectory(Lunar)
add_subdirectory(Mizu)
add_subdirectory(Modern)
add_subdirectory(Orbit)

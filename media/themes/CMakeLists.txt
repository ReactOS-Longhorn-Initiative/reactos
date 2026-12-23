
function(add_vtheme name)
    set(folder "${CMAKE_CURRENT_SOURCE_DIR}/${name}")
    set(style "${CMAKE_CURRENT_BINARY_DIR}/${name}/${name}.msstyles")
    file(GLOB_RECURSE inputs CONFIGURE_DEPENDS "${folder}/*.xml" "${folder}/images/*")

    add_custom_command(
        OUTPUT "${style}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/${name}"
        COMMAND native-vthemec compile "${folder}/theme.xml" -o "${style}" -m ${ARCH}
        COMMAND native-vthemec check "${style}"
        DEPENDS native-vthemec ${inputs}
        VERBATIM)
    add_custom_target(vtheme_${name} ALL DEPENDS "${style}")
    add_cd_file(TARGET vtheme_${name} FILE "${style}" DESTINATION reactos/Resources/Themes/${name} FOR all)
endfunction()

add_vtheme(Orbit)
add_subdirectory(Orbit)

# Legacy styles use resource scripts and INI files.
# Blackshade is just a placeholder for now.
# add_subdirectory(Blackshade)
add_subdirectory(Lautus)
add_subdirectory(Lunar)
add_subdirectory(Mizu)
add_subdirectory(Modern)

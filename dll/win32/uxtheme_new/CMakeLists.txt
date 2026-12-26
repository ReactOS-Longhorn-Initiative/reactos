set(CMAKE_CXX_STANDARD 17)

remove_definitions(-D_WIN32_WINNT=0x502 -DWINVER=0x502)
add_definitions(-D_WIN32_WINNT=0x600 -DWINVER=0x600)

set(UXTHEME_NEW__GDIPLUS_OPACITY_HACK 1)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)

if(DLL_EXPORT_VERSION GREATER_EQUAL 0xA00)
    spec2def(uxtheme.dll uxtheme.spec ADD_IMPORTLIB)
else()
    set(UXTHEME_TREE_SPEC ${REACTOS_SOURCE_DIR}/dll/win32/uxtheme/uxtheme_vista.spec)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${UXTHEME_TREE_SPEC})
    file(READ ${UXTHEME_TREE_SPEC} UXTHEME_SPEC)
    string(REPLACE "102 stub GetThemeStream" "102 stdcall GetThemeStream(ptr long long long ptr ptr ptr)" UXTHEME_SPEC "${UXTHEME_SPEC}")
    string(REPLACE "55 stub DrawThemeParentBackgroundEx" "55 stdcall DrawThemeParentBackgroundEx(ptr ptr long ptr)" UXTHEME_SPEC "${UXTHEME_SPEC}")
    string(REPLACE "87 stub GetThemeBitMap" "87 stdcall GetThemeBitmap(ptr long long long long ptr)" UXTHEME_SPEC "${UXTHEME_SPEC}")
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/uxtheme_vista.spec "${UXTHEME_SPEC}")
    file(RELATIVE_PATH UXTHEME_SPEC_PATH ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/uxtheme_vista.spec)
    spec2def(uxtheme.dll ${UXTHEME_SPEC_PATH} ADD_IMPORTLIB)
endif()

list(APPEND SOURCE
    src/main.cpp
    src/UxThemeP.cpp
    src/model/ThemeFile.cpp
    src/load/PeModule.cpp
    src/load/Primitives.cpp
    src/load/VSUnpack.cpp
    src/load/ThemeLoader.cpp
    src/image/CUxImage.cpp
    src/image/Png.cpp
    src/image/CImageCache.cpp
    src/image/DrawInfo.cpp
    src/render/DrawBackground.cpp
    src/render/DrawText.cpp
    src/render/Glow.cpp
    src/nc/NcSupport.cpp
    src/nc/ThemeHooks.c
    src/nc/NonClient.c
    src/nc/NcScrollBar.c
    src/nc/NcMenu.cpp
    src/api/OpenThemeData.cpp
    src/api/Property.cpp
    src/api/WindowTheme.cpp
    src/api/CurrentVisualStyle.cpp
    src/api/Stream.cpp
    src/api/BufferedPaint.cpp
    src/api/DarkMode.cpp
    src/api/ImmersiveColor.cpp
    src/api/UxCtrl.cpp
    src/api/Draw.cpp
    src/api/HitTest.cpp
    src/api/Panning.cpp
    src/api/Stubs.cpp)

file(GLOB uxtheme_rc_deps ${CMAKE_CURRENT_SOURCE_DIR}/lang/*.rc)
add_rc_deps(uxtheme.rc ${uxtheme_rc_deps})

add_library(uxtheme MODULE
    ${SOURCE}
    uxtheme.rc
    ${CMAKE_CURRENT_BINARY_DIR}/uxtheme.def
    ${CMAKE_CURRENT_BINARY_DIR}/uxtheme_stubs.c)

if(MSVC)
    set_property(TARGET uxtheme APPEND_STRING PROPERTY LINK_FLAGS " /MAP")
endif()

set_module_type(uxtheme win32dll)
target_include_directories(uxtheme PRIVATE ${REACTOS_SOURCE_DIR}/sdk/include/reactos/libs/zlib)
target_link_libraries(uxtheme zlib)
add_importlibs(uxtheme user32 gdi32 advapi32 msvcrt kernel32 ntdll)
if(DLL_EXPORT_VERSION GREATER_EQUAL 0x600)
    target_compile_definitions(uxtheme PRIVATE UXTHEME_USE_DWM)
    add_delay_importlibs(uxtheme dwmapi)
endif()
add_dependencies(uxtheme psdk)
add_cd_file(TARGET uxtheme DESTINATION reactos/system32 FOR all)

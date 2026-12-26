list(APPEND SOURCE
    Core/CClassFactory.cpp
    Core/ClassInfoBase.cpp
    Core/Default.cpp
    Core/DuiAccessible.cpp
    Core/EventManager.cpp
    Core/MiscExports.cpp
    Core/NativeHwndHost.cpp
    Core/ParserTools.cpp
    Core/StyleSheet.cpp
    Core/StyleSheetImpl.cpp
    Core/Value.cpp
    Core/startup.cpp
    DirectUI.cpp
    Elements/AccessibleButton.cpp
    Elements/AnimationStrip.cpp
    Elements/AutoButton.cpp
    Elements/BaseScrollBar.cpp
    Elements/BaseScrollViewer.cpp
    Elements/Bind.cpp
    Elements/Browser.cpp
    Elements/Button.cpp
    Elements/CheckBoxGlyph.cpp
    Elements/Clipper.cpp
    Elements/ComboBox.cpp
    Elements/CommonControls/CCBase.cpp
    Elements/CommonControls/CCPushButton.cpp
    Elements/CommonControls/CCSysLink.cpp
    Elements/CommonControls/CommonControls.cpp
    Elements/DialogElement.cpp
    Elements/Edit.cpp
    Elements/Element.cpp
    Elements/ElementClassInfo.cpp
    Elements/ElementProvider.cpp
    Elements/HWNDElements/ElementWithHWND.cpp
    Elements/HWNDElements/HWNDElement.cpp
    Elements/HWNDElements/HWNDElementAccessible.cpp
    Elements/HWNDElements/HWNDHost.cpp
    Elements/HWNDElements/HWNDHostAccessible.cpp
    Elements/HWNDElements/HWNDHostClientAccessible.cpp
    Elements/HWNDElements/TouchHWNDElement.cpp
    Elements/Layouts/BorderLayout.cpp
    Elements/Layouts/FillLayout.cpp
    Elements/Layouts/FlowLayout.cpp
    Elements/Layouts/GridLayout.cpp
    Elements/Layouts/Layout.cpp
    Elements/Layouts/NineGridLayout.cpp
    Elements/Layouts/RowLayout.cpp
    Elements/Layouts/ShellBorderLayout.cpp
    Elements/Layouts/TableLayout.cpp
    Elements/Layouts/VerticalFlowLayout.cpp
    Elements/MiscTouchControls.cpp
    Elements/ModernProgressBar.cpp
    Elements/PushButton.cpp
    Elements/TouchButton.cpp
    Elements/TouchEdit2.cpp
    Elements/TouchScrollViewer.cpp
    Elements/TouchTooltip.cpp
    Elements/Viewer.cpp
    Elements/XBaby.cpp
    Parser/ByteCode.cpp
    Parser/DUIFactory.cpp
    Parser/DUIParsePlayer.cpp
    Parser/DUIParseRecorder.cpp
    Parser/DUIXmlParser.cpp
    Utils/AutoLock.cpp
    Utils/AutoThread.cpp
    Utils/CallstackTracker.cpp
    Utils/FontCache.cpp
    Utils/RangeValueProvider.cpp
    Utils/RefCountBase.cpp
    Utils/Utils.cpp
    Utils/XElement.cpp
    Utils/XProvider.cpp)

# Keep the compiler's import library for native ReactUI clients.
add_library(dui70 SHARED ${SOURCE} dui70.rc)

if(ARCH STREQUAL "i386" AND NOT MSVC)
    target_sources(dui70 PRIVATE Core/exports_i386.cpp dui70_i386.def)
endif()

reactui_target(dui70)
target_include_directories(dui70 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(dui70 PRIVATE DIRECTUI_EXPORTS)
set_module_type(dui70 win32dll)
set_target_cpp_properties(dui70 WITH_EXCEPTIONS)
target_link_libraries(dui70 cppstl uuid)
add_importlibs(dui70 duser uxtheme msimg32 shlwapi ole32 oleaut32 oleacc user32 gdi32 advapi32 msvcrt kernel32 ntdll)
add_dependencies(dui70 psdk)
add_cd_file(TARGET dui70 DESTINATION reactos/system32 FOR all)

if(MSVC)
    set(_dui70_implib ${CMAKE_CURRENT_BINARY_DIR}/dui70_exports.lib)
    target_link_options(dui70 PRIVATE /IMPLIB:${_dui70_implib})
else()
    set(_dui70_implib ${CMAKE_CURRENT_BINARY_DIR}/libdui70_exports.a)
    set(_dui70_def ${CMAKE_CURRENT_BINARY_DIR}/dui70_exports.def)
    target_link_options(dui70 PRIVATE -Wl,--out-implib,${_dui70_implib} -Wl,--output-def,${_dui70_def})
endif()

# Tells the build that linking dui70 produces the import library
add_custom_command(TARGET dui70 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo_append ""
    BYPRODUCTS ${_dui70_implib} ${_dui70_def})

add_library(libdui70 STATIC IMPORTED GLOBAL)
set_target_properties(libdui70 PROPERTIES IMPORTED_LOCATION ${_dui70_implib})

if(NOT MSVC)
    set(_delaylib ${CMAKE_CURRENT_BINARY_DIR}/libdui70_delayed.a)
    add_custom_command(
        OUTPUT ${_delaylib}
        COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/delayimports.cmake
        COMMAND ${CMAKE_DLLTOOL} --dllname dui70.dll --def dui70_delay.def
                --output-delaylib=${_delaylib} -t libdui70_delayed
        BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/dui70_delay.def
        DEPENDS dui70 ${_dui70_def} ${CMAKE_CURRENT_SOURCE_DIR}/delayimports.cmake
        VERBATIM)
    add_custom_target(libdui70_delayed_implib DEPENDS ${_delaylib})
    add_library(libdui70_delayed STATIC IMPORTED GLOBAL)
    set_target_properties(libdui70_delayed PROPERTIES IMPORTED_LOCATION ${_delaylib})
    add_dependencies(libdui70_delayed libdui70_delayed_implib)
endif()

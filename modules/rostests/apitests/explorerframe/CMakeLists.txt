
remove_definitions(-D_WIN32_WINNT=0x502 -DWINVER=0x502)
add_definitions(-D_WIN32_WINNT=0x601 -DWINVER=0x601)

list(APPEND SOURCE
    AddressEditBox.cpp
    BandSite.cpp
    BandSiteMenu.cpp
    BrowserAutomation.cpp
    BrowserScripting.cpp
    Classes.cpp
    Core.cpp
    DeskBar.cpp
    ExecuteCommand.cpp
    FrameWindow.cpp
    GlobalFolderSettings.cpp
    ItemsView.cpp
    Launchers.cpp
    LiveBands.cpp
    NamespaceTree.cpp
    NavigateTarget.cpp
    OrderList.cpp
    PropertyBag.cpp
    Registration.cpp
    SearchControls.cpp
    support.cpp
    TaskbarList.cpp
    testlist.c
    Threads.cpp
    ToolBands.cpp
    TreeEvents.cpp)

add_executable(explorerframe_apitest
    ${SOURCE}
    explorerframe_apitest.rc)

target_link_libraries(explorerframe_apitest uuid cpprt)
set_target_cpp_properties(explorerframe_apitest WITH_EXCEPTIONS WITH_RTTI)
set_module_type(explorerframe_apitest win32cui)
add_importlibs(explorerframe_apitest advapi32 comctl32 gdi32 shell32 oleaut32 ole32 shlwapi version msvcrt user32 kernel32 ntdll)
add_rostests_file(TARGET explorerframe_apitest)

#define STANDALONE
#include <apitest.h>

extern void func_AddressEditBox(void);
extern void func_BandSite(void);
extern void func_BandSiteMenu(void);
extern void func_BrowserAutomation(void);
extern void func_BrowserScripting(void);
extern void func_Classes(void);
extern void func_Core(void);
extern void func_DeskBar(void);
extern void func_ExecuteCommand(void);
extern void func_FrameWindow(void);
extern void func_GlobalFolderSettings(void);
extern void func_ItemsView(void);
extern void func_Launchers(void);
extern void func_LiveBands(void);
extern void func_NamespaceTree(void);
extern void func_NavigateTarget(void);
extern void func_OrderList(void);
extern void func_PropertyBag(void);
extern void func_Registration(void);
extern void func_SearchControls(void);
extern void func_TaskbarList(void);
extern void func_Threads(void);
extern void func_ToolBands(void);
extern void func_TreeEvents(void);

const struct test winetest_testlist[] =
{
    { "AddressEditBox", func_AddressEditBox },
    { "BandSite", func_BandSite },
    { "BandSiteMenu", func_BandSiteMenu },
    { "BrowserAutomation", func_BrowserAutomation },
    { "BrowserScripting", func_BrowserScripting },
    { "Classes", func_Classes },
    { "Core", func_Core },
    { "DeskBar", func_DeskBar },
    { "ExecuteCommand", func_ExecuteCommand },
    { "FrameWindow", func_FrameWindow },
    { "GlobalFolderSettings", func_GlobalFolderSettings },
    { "ItemsView", func_ItemsView },
    { "Launchers", func_Launchers },
    { "LiveBands", func_LiveBands },
    { "NamespaceTree", func_NamespaceTree },
    { "NavigateTarget", func_NavigateTarget },
    { "OrderList", func_OrderList },
    { "PropertyBag", func_PropertyBag },
    { "Registration", func_Registration },
    { "SearchControls", func_SearchControls },
    { "TaskbarList", func_TaskbarList },
    { "Threads", func_Threads },
    { "ToolBands", func_ToolBands },
    { "TreeEvents", func_TreeEvents },
    { 0, 0 }
};

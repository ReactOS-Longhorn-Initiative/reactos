/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the namespace tree control on a folder made for the test
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "treeevents.h"

#define TREE_TIMEOUT 5000

static WCHAR RootPath[MAX_PATH];
static const PCWSTR Children[] = { L"Alpha", L"Beta", L"Gamma" };

static
IShellItem *
WINAPI
GetItem(
    _In_opt_z_ PCWSTR Child)
{
    WCHAR Path[MAX_PATH];
    IShellItem *Item = NULL;

    lstrcpynW(Path, RootPath, ARRAYSIZE(Path));
    if (Child)
        PathAppendW(Path, Child);

    ok_hr(SHCreateItemFromParsingName(Path, NULL, EF_ARGS(IShellItem, &Item)), S_OK);
    return Item;
}

static
BOOL
WINAPI
IsNamed(
    _In_opt_ IShellItem *Item,
    _In_z_ PCWSTR Name)
{
    LPWSTR Text = NULL;
    BOOL Same;

    if (!Item || FAILED(Item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &Text)))
        return FALSE;

    Same = !_wcsicmp(Text, Name);
    CoTaskMemFree(Text);
    return Same;
}

static
DWORD
WINAPI
CountRoots(
    _In_ INameSpaceTreeControl *Tree)
{
    IShellItemArray *Roots = NULL;
    DWORD Count = 0;

    if (SUCCEEDED(Tree->GetRootItems(&Roots)) && Roots)
    {
        Roots->GetCount(&Count);
        Roots->Release();
    }

    return Count;
}

static
void
Test_BeforeInitialize(void)
{
    INameSpaceTreeControl2 *Tree;
    IShellBrowser *Browser = NULL;
    HWND Window = (HWND)EF_BAD_POINTER;
    IOleWindow *OleWindow = NULL;
    NSTCSTYLE Style = 0xCCCCCCCC;

    if (!EfCreateChecked(EfNamespaceTree, EF_ARGS(INameSpaceTreeControl2, &Tree)))
        return;

    ok_hr(Tree->SetTheme(L"Explorer"), E_FAIL);
    ok_hr(Tree->GetControlStyle(~0u, &Style), S_OK);
    ok_hex(Style, 0);

    ok_hr(Tree->QueryInterface(EF_ARGS(IOleWindow, &OleWindow)), S_OK);
    if (OleWindow)
    {
        ok_hr(OleWindow->GetWindow(&Window), S_OK);
        ok_ptr(Window, NULL);
        ok_hr(OleWindow->ContextSensitiveHelp(TRUE), E_NOTIMPL);
        OleWindow->Release();
    }

    ok_hr(Tree->QueryInterface(EF_ARGS(IShellBrowser, &Browser)), S_OK);
    if (Browser)
    {
        IShellView *View = NULL;
        IStream *Stream = NULL;
        LRESULT Result;

        ok_hr(Browser->BrowseObject(NULL, 0), E_NOTIMPL);
        ok_hr(Browser->EnableModelessSB(TRUE), E_NOTIMPL);
        ok_hr(Browser->GetControlWindow(FCW_TREE, &Window), E_NOTIMPL);
        ok_hr(Browser->GetViewStateStream(STGM_READ, &Stream), E_NOTIMPL);
        ok_hr(Browser->QueryActiveShellView(&View), E_NOTIMPL);
        ok_hr(Browser->SendControlMsg(FCW_TREE, WM_NULL, 0, 0, &Result), E_NOTIMPL);
        ok_hr(Browser->SetStatusTextSB(L""), E_NOTIMPL);
        Browser->Release();
    }

    ok_int(Tree->Release(), 0);
}

static
void
Test_Styles(
    _In_ INameSpaceTreeControl2 *Tree,
    _In_ HWND TreeView)
{
    NSTCSTYLE Style = 0;
    NSTCSTYLE2 Style2 = (NSTCSTYLE2)~0;

    ok_hr(Tree->GetControlStyle(~0u, &Style), S_OK);
    ok_hex(Style, NSTCS_HASEXPANDOS | NSTCS_BORDER | NSTCS_TABSTOP | NSTCS_SHOWSELECTIONALWAYS);
    ok_hr(Tree->GetControlStyle(NSTCS_HASEXPANDOS | NSTCS_HASLINES, &Style), S_OK);
    ok_hex(Style, NSTCS_HASEXPANDOS);

    DWORD Window = GetWindowLongW(TreeView, GWL_STYLE);
    ok(Window & TVS_HASBUTTONS, "Style is 0x%lx\n", Window);
    ok(Window & TVS_SHOWSELALWAYS, "Style is 0x%lx\n", Window);
    ok(!(Window & TVS_HASLINES), "Style is 0x%lx\n", Window);
    ok(!(Window & TVS_FULLROWSELECT), "Style is 0x%lx\n", Window);

    /* Bits outside the mask stay as they were */
    ok_hr(Tree->SetControlStyle(NSTCS_HASEXPANDOS | NSTCS_FULLROWSELECT, NSTCS_FULLROWSELECT),
          S_OK);
    ok_hr(Tree->GetControlStyle(~0u, &Style), S_OK);
    ok_hex(Style, NSTCS_FULLROWSELECT | NSTCS_BORDER | NSTCS_TABSTOP | NSTCS_SHOWSELECTIONALWAYS);
    Window = GetWindowLongW(TreeView, GWL_STYLE);
    ok(Window & TVS_FULLROWSELECT, "Style is 0x%lx\n", Window);
    ok(!(Window & TVS_HASBUTTONS), "Style is 0x%lx\n", Window);
    ok_hr(Tree->SetControlStyle(NSTCS_HASEXPANDOS | NSTCS_FULLROWSELECT, NSTCS_HASEXPANDOS), S_OK);

    ok_hr(Tree->GetControlStyle2((NSTCSTYLE2)~0, &Style2), S_OK);
    ok_hex(Style2, NSTCS2_DEFAULT);
    ok_hr(Tree->SetControlStyle2(NSTCS2_INTERRUPTNOTIFICATIONS, NSTCS2_INTERRUPTNOTIFICATIONS),
          S_OK);
    ok_hr(Tree->GetControlStyle2((NSTCSTYLE2)~0, &Style2), S_OK);
    ok_hex(Style2, NSTCS2_INTERRUPTNOTIFICATIONS);
    ok_hr(Tree->SetControlStyle2(NSTCS2_INTERRUPTNOTIFICATIONS, NSTCS2_DEFAULT), S_OK);
}

static
void
Test_Advise(
    _In_ INameSpaceTreeControl2 *Tree,
    _In_ CTreeEvents *Events)
{
    CTreeEvents Other;
    CEfSite Unknown(NULL);
    DWORD Cookie = 0xCCCCCCCC;

    ok_hr(Tree->TreeAdvise(static_cast<IOleWindow *>(&Unknown), &Cookie), E_FAIL);
    ok_int(Cookie, 0);
    ok(Unknown.Refs == 1, "The refused object has %ld references\n", Unknown.Refs);

    ok_hr(Tree->TreeAdvise(&Other, &Cookie), S_OK);
    ok_int(Cookie, 1);
    Cookie = 0xCCCCCCCC;
    ok_hr(Tree->TreeAdvise(Events, &Cookie), E_FAIL);
    ok_int(Cookie, 0);

    /* The cookie is not looked at */
    ok_hr(Tree->TreeUnadvise(0x7777), S_OK);
    ok(Other.Refs == 1, "The old client has %ld references\n", Other.Refs);
    ok_hr(Tree->TreeUnadvise(1), S_OK);

    ok_hr(Tree->TreeAdvise(Events, &Cookie), S_OK);
    ok_int(Cookie, 1);
}

static
void
Test_UnknownItem(
    _In_ INameSpaceTreeControl2 *Tree)
{
    IShellItem *Item = GetItem(NULL);
    IShellItem *Next = (IShellItem *)EF_BAD_POINTER;
    IShellItemArray *Selected = NULL;
    NSTCITEMSTATE State = 0xCCCCCCCC;
    int Custom = 0;
    RECT Rect;

    ok_int(CountRoots(Tree), 0);
    ok_hr(Tree->GetItemState(Item, NSTCIS_SELECTED, &State), E_INVALIDARG);
    ok_hex(State, NSTCIS_NONE);
    ok_hr(Tree->GetItemCustomState(Item, &Custom), E_INVALIDARG);
    ok_hr(Tree->SetItemCustomState(Item, 1), E_INVALIDARG);
    ok_hr(Tree->EnsureItemVisible(Item), E_INVALIDARG);
    ok_hr(Tree->GetItemRect(Item, &Rect), E_INVALIDARG);
    ok_hr(Tree->GetNextItem(Item, NSTCGNI_NEXT, &Next), E_INVALIDARG);
    ok_hr(Tree->GetNextItem(NULL, NSTCGNI_FIRSTVISIBLE, &Next), E_FAIL);
    ok_ptr(Next, NULL);
    ok_hr(Tree->GetSelectedItems(&Selected), E_FAIL);
    ok_hr(Tree->RemoveRoot(Item), E_FAIL);
    ok_hr(Tree->CollapseAll(), S_OK);
    Item->Release();
}

static
void
Test_ItemState(
    _In_ INameSpaceTreeControl2 *Tree,
    _In_ IShellItem *Item)
{
    NSTCITEMSTATE State = 0;
    int Custom = 77;

    ok_hr(Tree->SetItemState(Item, NSTCIS_BOLD, NSTCIS_BOLD), S_OK);
    ok_hr(Tree->GetItemState(Item, NSTCIS_BOLD | NSTCIS_DISABLED, &State), S_OK);
    ok_hex(State, NSTCIS_BOLD);
    ok_hr(Tree->SetItemState(Item, NSTCIS_DISABLED, NSTCIS_DISABLED), S_OK);
    ok_hr(Tree->GetItemState(Item, NSTCIS_DISABLED, &State), S_OK);
    ok_hex(State, NSTCIS_DISABLED);
    ok_hr(Tree->SetItemState(Item, NSTCIS_BOLD | NSTCIS_DISABLED, NSTCIS_NONE), S_OK);
    ok_hr(Tree->GetItemState(Item, NSTCIS_BOLD | NSTCIS_DISABLED, &State), S_OK);
    ok_hex(State, NSTCIS_NONE);

    ok_hr(Tree->GetItemCustomState(Item, &Custom), S_OK);
    ok_int(Custom, 0);
    ok_hr(Tree->SetItemCustomState(Item, 3), S_OK);
    ok_hr(Tree->GetItemCustomState(Item, &Custom), S_OK);
    ok_int(Custom, 3);
    ok_hr(Tree->SetItemCustomState(Item, 0), S_OK);
}

static
void
Test_Navigation(
    _In_ INameSpaceTreeControl2 *Tree,
    _In_ CTreeEvents *Events)
{
    IShellItem *Root = GetItem(NULL);
    IShellItem *Item = NULL, *Next = NULL, *Hit = NULL;
    IShellItemArray *Selected = NULL;
    NSTCITEMSTATE State = 0;
    DWORD Count = 0;
    POINT Point;
    RECT Rect;

    ok_hr(Tree->SetItemState(Root, NSTCIS_EXPANDED, NSTCIS_EXPANDED), S_OK);
    EF_WAIT(Events->Added >= 1 + ARRAYSIZE(Children), TREE_TIMEOUT);
    ok_int(Events->Added, 1 + ARRAYSIZE(Children));
    EF_WAIT(Events->AfterExpand, TREE_TIMEOUT);
    ok(Events->BeforeExpand >= 1, "OnBeforeExpand was not called\n");
    ok(Events->AfterExpand >= 1, "OnAfterExpand was not called\n");
    ok_hr(Tree->GetItemState(Root, NSTCIS_EXPANDED, &State), S_OK);
    ok_hex(State, NSTCIS_EXPANDED);

    /* The children come in the order of the folder, and files stay out */
    ok_hr(Tree->GetNextItem(Root, NSTCGNI_CHILD, &Item), S_OK);
    for (UINT i = 0; i < ARRAYSIZE(Children) && Item; i++)
    {
        ok(IsNamed(Item, Children[i]), "Child %u is not %S\n", i, Children[i]);
        ok_hr(Tree->GetNextItem(Item, NSTCGNI_PARENT, &Next), S_OK);
        ok(IsNamed(Next, PathFindFileNameW(RootPath)), "Child %u has another parent\n", i);
        EfRelease(Next);

        HRESULT Result = Tree->GetNextItem(Item, NSTCGNI_NEXT, &Next);
        ok_hr(Result, (i + 1 < ARRAYSIZE(Children)) ? S_OK : E_FAIL);
        Item->Release();
        Item = Next;
        Next = NULL;
    }
    ok_ptr(Item, NULL);

    IShellItem *Second = GetItem(Children[1]);
    ok_hr(Tree->GetNextItem(Second, NSTCGNI_PREV, &Next), S_OK);
    ok(IsNamed(Next, Children[0]), "The previous item is wrong\n");
    EfRelease(Next);
    ok_hr(Tree->GetNextItem(Second, NSTCGNI_NEXTVISIBLE, &Next), S_OK);
    ok(IsNamed(Next, Children[2]), "The next visible item is wrong\n");
    EfRelease(Next);
    ok_hr(Tree->GetNextItem(Second, NSTCGNI_PREVVISIBLE, &Next), S_OK);
    ok(IsNamed(Next, Children[0]), "The previous visible item is wrong\n");
    EfRelease(Next);
    ok_hr(Tree->GetNextItem(NULL, NSTCGNI_FIRSTVISIBLE, &Next), S_OK);
    ok(IsNamed(Next, PathFindFileNameW(RootPath)), "The first visible item is wrong\n");
    EfRelease(Next);
    ok_hr(Tree->GetNextItem(NULL, NSTCGNI_LASTVISIBLE, &Next), S_OK);
    ok(IsNamed(Next, Children[2]), "The last visible item is wrong\n");
    EfRelease(Next);
    ok_hr(Tree->GetNextItem(Second, (NSTCGNI)99, &Next), E_INVALIDARG);
    ok_hr_ver(Tree->GetNextItem(Second, NSTCGNI_NEXT, NULL), E_NOTIMPL, E_POINTER);

    /* Rectangles are in screen coordinates and hit points in client ones */
    ok_hr(Tree->EnsureItemVisible(Second), S_OK);
    ok_hr(Tree->GetItemRect(Second, &Rect), S_OK);
    ok(Rect.right > Rect.left && Rect.bottom > Rect.top, "The item has no size\n");
    HWND Window = NULL;
    IUnknown_GetWindow(Tree, &Window);
    Point.x = Rect.left + 40;
    Point.y = (Rect.top + Rect.bottom) / 2;
    ScreenToClient(Window, &Point);
    ok_hr(Tree->HitTest(&Point, &Hit), S_OK);
    ok(IsNamed(Hit, Children[1]), "The hit item is wrong\n");
    EfRelease(Hit);

    Point.x = Point.y = -100;
    Hit = (IShellItem *)EF_BAD_POINTER;
    ok_hr(Tree->HitTest(&Point, &Hit), S_FALSE);
    ok_ptr(Hit, NULL);
    ok_hr(Tree->HitTest(NULL, &Hit), E_POINTER);
    ok_hr(Tree->HitTest(&Point, NULL), E_POINTER);

    Events->Selections = 0;
    ok_hr(Tree->SetItemState(Second, NSTCIS_SELECTED, NSTCIS_SELECTED), S_OK);
    EF_WAIT(Events->Selections, TREE_TIMEOUT);
    ok(Events->Selections >= 1, "OnSelectionChanged was not called\n");
    ok_hr(Tree->GetItemState(Second, NSTCIS_SELECTED, &State), S_OK);
    ok_hex(State, NSTCIS_SELECTED);
    ok_hr(Tree->GetSelectedItems(&Selected), S_OK);
    if (Selected)
    {
        Selected->GetCount(&Count);
        ok_int(Count, 1);
        Selected->GetItemAt(0, &Item);
        ok(IsNamed(Item, Children[1]), "The selected item is wrong\n");
        EfRelease(Item);
        EfRelease(Selected);
    }

    Test_ItemState(Tree, Second);
    Second->Release();

    ok_hr(Tree->CollapseAll(), S_OK);
    ok_hr(Tree->GetItemState(Root, NSTCIS_EXPANDED, &State), S_OK);
    ok_hex(State, NSTCIS_NONE);
    Root->Release();
}

static
void
Test_Roots(
    _In_ INameSpaceTreeControl2 *Tree,
    _In_ CTreeEvents *Events)
{
    IShellItem *Items[ARRAYSIZE(Children)];
    IShellItemArray *Roots = NULL;
    IShellItem *Item = NULL;
    static const UINT Expected[] = { 2, 0, 1 };

    ok_hr(Tree->RemoveAllRoots(), S_OK);
    ok_int(CountRoots(Tree), 0);
    ok_int(Events->RootsDeleted, 1);
    Events->RootsAdded = Events->RootsDeleted = 0;

    for (UINT i = 0; i < ARRAYSIZE(Items); i++)
        Items[i] = GetItem(Children[i]);

    /* An index past the end appends */
    ok_hr(Tree->AppendRoot(Items[0], SHCONTF_FOLDERS, NSTCRS_VISIBLE, NULL), S_OK);
    ok_hr(Tree->InsertRoot(99, Items[1], SHCONTF_FOLDERS, NSTCRS_VISIBLE, NULL), S_OK);
    ok_hr(Tree->InsertRoot(0, Items[2], SHCONTF_FOLDERS, NSTCRS_VISIBLE, NULL), S_OK);
    ok_int(Events->RootsAdded, 3);

    ok_hr(Tree->GetRootItems(&Roots), S_OK);
    if (Roots)
    {
        for (UINT i = 0; i < ARRAYSIZE(Expected); i++)
        {
            ok_hr(Roots->GetItemAt(i, &Item), S_OK);
            ok(IsNamed(Item, Children[Expected[i]]), "Root %u is not %S\n", i,
               Children[Expected[i]]);
            EfRelease(Item);
        }
        Roots->Release();
    }

    ok_hr(Tree->RemoveRoot(Items[0]), S_OK);
    ok_int(CountRoots(Tree), 2);
    ok_int(Events->RootsDeleted, 1);
    ok_hr(Tree->RemoveRoot(Items[0]), E_FAIL);
    ok_hr(Tree->RemoveAllRoots(), S_OK);
    ok_int(CountRoots(Tree), 0);

    for (UINT i = 0; i < ARRAYSIZE(Items); i++)
        Items[i]->Release();
}

static
void
Test_VisualProperties(
    _In_ INameSpaceTreeControl2 *Tree,
    _In_ HWND TreeView)
{
    IEfVisualProperties *Visual = NULL;
    LOGFONTW Font = { 0 };
    COLORREF Color = 0;
    int Height = 0;

    ok_hr(Tree->QueryInterface(IID_IEfVisualProperties, (void **)&Visual), S_OK);
    if (!Visual)
        return;

    ok_hr(Visual->SetWatermark(NULL, 0), E_NOTIMPL);
    ok_hr_ver(Visual->GetFont(&Font), E_NOTIMPL, S_OK);
    ZeroMemory(&Font, sizeof(Font));

    ok_hr(Visual->SetColor(EF_COLOR_TEXT, RGB(1, 2, 3)), S_OK);
    ok_hr(Visual->GetColor(EF_COLOR_TEXT, &Color), S_OK);
    ok_hex(Color, RGB(1, 2, 3));
    ok_hex(TreeView_GetTextColor(TreeView), RGB(1, 2, 3));
    ok_hr(Visual->SetColor(EF_COLOR_BACKGROUND, RGB(4, 5, 6)), S_OK);
    ok_hr(Visual->GetColor(EF_COLOR_BACKGROUND, &Color), S_OK);
    ok_hex(Color, RGB(4, 5, 6));
    ok_hr(Visual->SetColor(99, RGB(4, 5, 6)), E_INVALIDARG);
    ok_hr(Visual->GetColor(99, &Color), E_INVALIDARG);

    ok_hr(Visual->SetItemHeight(30), S_OK);
    ok_hr(Visual->GetItemHeight(&Height), S_OK);
    ok_int(Height, 30);
    ok_int(TreeView_GetItemHeight(TreeView), 30);

    lstrcpynW(Font.lfFaceName, L"Tahoma", ARRAYSIZE(Font.lfFaceName));
    Font.lfHeight = -11;
    ok_hr(Visual->SetFont(&Font, TRUE), S_OK);
    ZeroMemory(&Font, sizeof(Font));
    GetObjectW((HFONT)SendMessageW(TreeView, WM_GETFONT, 0, 0), sizeof(Font), &Font);
    ok_wstr(Font.lfFaceName, L"Tahoma");
    ok_int(Font.lfHeight, -11);
    Visual->Release();
}

static
void
Test_Site(
    _In_ INameSpaceTreeControl2 *Tree)
{
    CEfSite Site(NULL);
    IObjectWithSite *WithSite = NULL;
    IUnknown *Found = NULL;

    ok_hr(Tree->QueryInterface(EF_ARGS(IObjectWithSite, &WithSite)), S_OK);
    if (!WithSite)
        return;

    ok_hr(WithSite->SetSite(static_cast<IOleWindow *>(&Site)), S_OK);
    ok_hr(WithSite->GetSite(IID_IUnknown, (void **)&Found), S_OK);
    ok_ptr(Found, static_cast<IOleWindow *>(&Site));
    EfRelease(Found);
    ok_hr(WithSite->SetSite(NULL), S_OK);
    ok_hr(WithSite->GetSite(IID_IUnknown, (void **)&Found), E_FAIL);
    ok(Site.Refs == 1, "The site has %ld references left\n", Site.Refs);
    WithSite->Release();
}

static
void
Test_Control(void)
{
    INameSpaceTreeControl2 *Tree;
    CTreeEvents Events;
    HWND Host, Window = NULL, TreeView;
    RECT Rect = { 10, 20, 310, 320 };
    RECT Found;

    if (!EfCreateChecked(EfNamespaceTree, EF_ARGS(INameSpaceTreeControl2, &Tree)))
        return;

    Host = EfCreateHost();
    ok_hr(Tree->Initialize(Host, &Rect, NSTCS_HASEXPANDOS | NSTCS_BORDER | NSTCS_TABSTOP |
                                        NSTCS_SHOWSELECTIONALWAYS), S_OK);
    ok_hr(IUnknown_GetWindow(Tree, &Window), S_OK);

    ok(EfHasClass(Window, L"NamespaceTreeControl"), "The window has another class\n");
    ok_ptr(GetParent(Window), Host);
    ok((GetWindowLongW(Window, GWL_STYLE) & (WS_CHILD | WS_VISIBLE | WS_BORDER)) ==
       (WS_CHILD | WS_VISIBLE | WS_BORDER), "Style is 0x%lx\n", GetWindowLongW(Window, GWL_STYLE));
    ok(GetWindowLongW(Window, GWL_EXSTYLE) & WS_EX_CONTROLPARENT, "Extended style is 0x%lx\n",
       GetWindowLongW(Window, GWL_EXSTYLE));
    GetWindowRect(Window, &Found);
    MapWindowPoints(NULL, Host, (POINT *)&Found, 2);
    ok(EqualRect(&Found, &Rect), "The window is at %ld,%ld,%ld,%ld\n",
       Found.left, Found.top, Found.right, Found.bottom);

    TreeView = FindWindowExW(Window, NULL, WC_TREEVIEWW, NULL);
    ok(TreeView != NULL, "There is no tree view\n");
    if (!Window || !TreeView)
    {
        DestroyWindow(Host);
        Tree->Release();
        return;
    }

    Test_Styles(Tree, TreeView);
    Test_Site(Tree);
    ok_hr(Tree->SetTheme(L"Explorer"), S_OK);
    ok_hr(Tree->SetTheme(NULL), S_OK);
    Test_UnknownItem(Tree);
    Test_Advise(Tree, &Events);

    IShellItem *Root = GetItem(NULL);
    ok_hr(Tree->AppendRoot(Root, SHCONTF_FOLDERS, NSTCRS_VISIBLE, NULL), S_OK);
    Root->Release();
    ok_int(Events.RootsAdded, 1);
    ok_int(CountRoots(Tree), 1);

    Test_Navigation(Tree, &Events);
    Test_VisualProperties(Tree, TreeView);
    Test_Roots(Tree, &Events);

    ok_hr(Tree->TreeUnadvise(1), S_OK);
    ok(Events.Refs == 1, "The client has %ld references left\n", Events.Refs);
    DestroyWindow(Host);
    ok(!IsWindow(Window), "The tree outlived its parent\n");

    /* Background work may still hold the object for a moment */
    EF_WAIT(EfGetRefs(Tree) == 1, TREE_TIMEOUT);
    ok_int(Tree->Release(), 0);
}

static
void
Test_DefaultRect(void)
{
    INameSpaceTreeControl *Tree;
    HWND Host, Window = NULL;
    RECT Client, Found;

    if (!EfCreateChecked(EfNamespaceTree, EF_ARGS(INameSpaceTreeControl, &Tree)))
        return;

    Host = EfCreateHost();
    ok_hr(Tree->Initialize(Host, NULL, 0), S_OK);
    ok_hr(IUnknown_GetWindow(Tree, &Window), S_OK);

    GetClientRect(Host, &Client);
    GetWindowRect(Window, &Found);
    MapWindowPoints(NULL, Host, (POINT *)&Found, 2);
    ok(EqualRect(&Found, &Client), "The window does not fill its parent\n");
    ok(!(GetWindowLongW(Window, GWL_STYLE) & WS_BORDER), "The window has a border\n");
    ok(!(GetWindowLongW(Window, GWL_EXSTYLE) & WS_EX_CONTROLPARENT), "It is a control parent\n");

    DestroyWindow(Host);
    Tree->Release();
}

START_TEST(NamespaceTree)
{
    WCHAR Path[MAX_PATH];
    HANDLE File;

    if (!EfStart())
        return;

    GetTempPathW(ARRAYSIZE(Path), Path);
    GetLongPathNameW(Path, Path, ARRAYSIZE(Path));
    wsprintfW(RootPath, L"%sef_tree_%lu", Path, GetCurrentProcessId());
    CreateDirectoryW(RootPath, NULL);
    for (UINT i = 0; i < ARRAYSIZE(Children); i++)
    {
        PathCombineW(Path, RootPath, Children[i]);
        CreateDirectoryW(Path, NULL);
    }
    PathCombineW(Path, RootPath, L"File.txt");
    File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CloseHandle(File);

    Test_BeforeInitialize();
    Test_DefaultRect();
    Test_Control();

    DeleteFileW(Path);
    for (UINT i = 0; i < ARRAYSIZE(Children); i++)
    {
        PathCombineW(Path, RootPath, Children[i]);
        RemoveDirectoryW(Path);
    }
    ok(RemoveDirectoryW(RootPath), "Cannot remove %S, error %lu\n", RootPath, GetLastError());
}

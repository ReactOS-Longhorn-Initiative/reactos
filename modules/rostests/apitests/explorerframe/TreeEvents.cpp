/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests how the namespace tree control works with its clients and the file system
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "treeevents.h"

#define TREE_TIMEOUT 5000

/* Public since Vista, but not in the ReactOS headers yet */
#ifndef TVM_GETEXTENDEDSTYLE
#define TVM_GETEXTENDEDSTYLE        (TV_FIRST + 45)
#define TVS_EX_NOSINGLECOLLAPSE     0x0001
#define TVS_EX_RICHTOOLTIP          0x0010
#define TVS_EX_AUTOHSCROLL          0x0020
#define TVS_EX_FADEINOUTEXPANDOS    0x0040
#endif

static WCHAR RootPath[MAX_PATH];
static const PCWSTR Children[] = { L"Alpha", L"Beta", L"Gamma" };

/* Answers the events the way a test asks for and remembers the arguments */
class CTreeScript :
    public CTreeEvents,
    public INameSpaceTreeControlCustomDraw
{
public:
    HRESULT ClickResult, KeyResult, StateResult;
    UINT Clicks, Keys, EditBegins, EditEnds, Tips, StateChanges;
    UINT Paints, PaintEnds, ItemPaints, ItemPaintEnds;
    NSTCEHITTEST LastHit;
    NSTCECLICKTYPE LastClick;
    UINT LastKeyMessage;
    WPARAM LastKey;
    WCHAR LastItem[MAX_PATH];

    CTreeScript() :
        ClickResult(S_OK), KeyResult(S_OK), StateResult(S_FALSE),
        Clicks(0), Keys(0), EditBegins(0), EditEnds(0), Tips(0), StateChanges(0),
        Paints(0), PaintEnds(0), ItemPaints(0), ItemPaintEnds(0),
        LastHit(NSTCEHT_NOWHERE), LastClick(NSTCECT_BUTTON), LastKeyMessage(0), LastKey(0)
    {
        LastItem[0] = UNICODE_NULL;
    }

    void
    Remember(
        _In_opt_ IShellItem *Item)
    {
        LPWSTR Text = NULL;

        LastItem[0] = UNICODE_NULL;
        if (Item && SUCCEEDED(Item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &Text)))
        {
            lstrcpynW(LastItem, Text, ARRAYSIZE(LastItem));
            CoTaskMemFree(Text);
        }
    }

    STDMETHODIMP
    QueryInterface(
        _In_ REFIID riid,
        _Outptr_ void **ppv) override
    {
        if (riid != IID_INameSpaceTreeControlCustomDraw)
            return CTreeEvents::QueryInterface(riid, ppv);

        *ppv = static_cast<INameSpaceTreeControlCustomDraw *>(this);
        AddRef();
        return S_OK;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return CTreeEvents::AddRef(); }
    STDMETHODIMP_(ULONG) Release() override { return CTreeEvents::Release(); }

    STDMETHODIMP
    OnItemClick(
        _In_ IShellItem *psi,
        _In_ NSTCEHITTEST nstceHitTest,
        _In_ NSTCECLICKTYPE nstceClickType) override
    {
        Clicks++;
        LastHit = nstceHitTest;
        LastClick = nstceClickType;
        Remember(psi);
        return ClickResult;
    }

    STDMETHODIMP
    OnKeyboardInput(
        _In_ UINT uMsg,
        _In_ WPARAM wParam,
        _In_ LPARAM lParam) override
    {
        Keys++;
        LastKeyMessage = uMsg;
        LastKey = wParam;
        return KeyResult;
    }

    STDMETHODIMP
    OnBeginLabelEdit(
        _In_ IShellItem *psi) override
    {
        EditBegins++;
        Remember(psi);
        return S_OK;
    }

    STDMETHODIMP
    OnEndLabelEdit(
        _In_ IShellItem *psi) override
    {
        EditEnds++;
        return S_OK;
    }

    STDMETHODIMP
    OnGetToolTip(
        _In_ IShellItem *psi,
        _Out_writes_(cchTip) LPWSTR pszTip,
        _In_ int cchTip) override
    {
        Tips++;
        Remember(psi);
        lstrcpynW(pszTip, L"Tip of the client", cchTip);
        return S_OK;
    }

    STDMETHODIMP
    OnBeforeStateImageChange(
        _In_ IShellItem *psi) override
    {
        StateChanges++;
        Remember(psi);
        return StateResult;
    }

    STDMETHODIMP
    PrePaint(
        _In_ HDC hdc,
        _In_ RECT *prc,
        _Out_ LRESULT *plres) override
    {
        Paints++;
        *plres = CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
        return S_OK;
    }

    STDMETHODIMP
    PostPaint(
        _In_ HDC hdc,
        _In_ RECT *prc) override
    {
        PaintEnds++;
        return S_OK;
    }

    STDMETHODIMP
    ItemPrePaint(
        _In_ HDC hdc,
        _In_ RECT *prc,
        _In_ NSTCCUSTOMDRAW *pItem,
        _Inout_ COLORREF *pclrText,
        _Inout_ COLORREF *pclrTextBk,
        _Out_ LRESULT *plres) override
    {
        ItemPaints++;
        ok(pItem->psi != NULL, "There is no item to draw\n");
        ok(pItem->pszText && *pItem->pszText, "The item has no text\n");
        ok(pItem->himl != NULL, "The item has no image list\n");
        ok_win7(pItem->iIndent > 0, "The indent is %d\n", pItem->iIndent);
        *plres = CDRF_NOTIFYPOSTPAINT;
        return S_OK;
    }

    STDMETHODIMP
    ItemPostPaint(
        _In_ HDC hdc,
        _In_ RECT *prc,
        _In_ NSTCCUSTOMDRAW *pItem) override
    {
        ItemPaintEnds++;
        return S_OK;
    }
};

/* Hides one child by name */
class CHideOne : public IShellItemFilter
{
public:
    LONG Refs;
    UINT Asked;

    CHideOne() :
        Refs(1), Asked(0)
    {
    }

    STDMETHODIMP
    QueryInterface(
        _In_ REFIID riid,
        _Outptr_ void **ppv) override
    {
        *ppv = NULL;
        if (riid != IID_IUnknown && riid != IID_IShellItemFilter)
            return E_NOINTERFACE;

        *ppv = this;
        AddRef();
        return S_OK;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&Refs); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&Refs); }

    STDMETHODIMP
    IncludeItem(
        _In_ IShellItem *psi) override
    {
        LPWSTR Text = NULL;
        HRESULT Result = S_OK;

        InterlockedIncrement((LONG *)&Asked);
        if (SUCCEEDED(psi->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &Text)))
        {
            if (!_wcsicmp(Text, Children[1]))
                Result = S_FALSE;
            CoTaskMemFree(Text);
        }

        return Result;
    }

    STDMETHODIMP
    GetEnumFlagsForItem(
        _In_ IShellItem *psi,
        _Out_ SHCONTF *pgrfFlags) override
    {
        *pgrfFlags = SHCONTF_FOLDERS;
        return S_OK;
    }
};

typedef struct
{
    INameSpaceTreeControl2 *Tree;
    IShellItem *Root;
    HWND Host;
    HWND Window;
    HWND TreeView;
} TREE;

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
VOID
WINAPI
CloseTree(
    _Inout_ TREE *Tree)
{
    if (Tree->Host)
        DestroyWindow(Tree->Host);
    EfRelease(Tree->Root);
    if (Tree->Tree)
    {
        Tree->Tree->TreeUnadvise(1);
        EF_WAIT(EfGetRefs(Tree->Tree) == 1, TREE_TIMEOUT);
        ok_int(Tree->Tree->Release(), 0);
    }
    ZeroMemory(Tree, sizeof(*Tree));
}

/* Makes a tree without roots */
static
BOOL
WINAPI
OpenTree(
    _Out_ TREE *Tree,
    _In_ NSTCSTYLE Style,
    _In_opt_ INameSpaceTreeControlEvents *Events)
{
    DWORD Cookie;

    ZeroMemory(Tree, sizeof(*Tree));
    if (!EfCreateChecked(EfNamespaceTree, EF_ARGS(INameSpaceTreeControl2, &Tree->Tree)))
        return FALSE;

    Tree->Host = EfCreateHost();
    ok_hr(Tree->Tree->Initialize(Tree->Host, NULL, Style), S_OK);
    if (Events)
        ok_hr(Tree->Tree->TreeAdvise(Events, &Cookie), S_OK);

    IUnknown_GetWindow(Tree->Tree, &Tree->Window);
    Tree->TreeView = FindWindowExW(Tree->Window, NULL, WC_TREEVIEWW, NULL);
    ok(Tree->TreeView != NULL, "There is no tree view\n");
    if (!Tree->TreeView)
    {
        CloseTree(Tree);
        return FALSE;
    }

    return TRUE;
}

static
UINT
WINAPI
CountChildren(
    _In_ const TREE *Tree)
{
    HTREEITEM Item = TreeView_GetRoot(Tree->TreeView);
    UINT Count = 0;

    for (Item = TreeView_GetChild(Tree->TreeView, Item); Item;
         Item = TreeView_GetNextSibling(Tree->TreeView, Item))
    {
        Count++;
    }

    return Count;
}

static
HTREEITEM
WINAPI
FindChildItem(
    _In_ const TREE *Tree,
    _In_z_ PCWSTR Name)
{
    HTREEITEM Item = TreeView_GetRoot(Tree->TreeView);
    WCHAR Text[MAX_PATH];
    TVITEMW Info;

    for (Item = TreeView_GetChild(Tree->TreeView, Item); Item;
         Item = TreeView_GetNextSibling(Tree->TreeView, Item))
    {
        Text[0] = UNICODE_NULL;
        Info.mask = TVIF_TEXT;
        Info.hItem = Item;
        Info.pszText = Text;
        Info.cchTextMax = ARRAYSIZE(Text);
        SendMessageW(Tree->TreeView, TVM_GETITEMW, 0, (LPARAM)&Info);
        if (Info.pszText && !_wcsicmp(Info.pszText, Name))
            return Item;
    }

    return NULL;
}

static
VOID
WINAPI
AddRoot(
    _Inout_ TREE *Tree,
    _In_ SHCONTF Flags,
    _In_ UINT Expected,
    _In_opt_ IShellItemFilter *Filter)
{
    Tree->Root = GetItem(NULL);
    ok_hr(Tree->Tree->AppendRoot(Tree->Root, Flags, NSTCRS_EXPANDED, Filter), S_OK);
    EF_WAIT(CountChildren(Tree) >= Expected, TREE_TIMEOUT);
    ok_int(CountChildren(Tree), Expected);
}

/* The style bits a new tree view gets for each control style */
static
void
Test_StyleMap(void)
{
    static const struct
    {
        NSTCSTYLE Control;
        DWORD Style;
        DWORD ExStyle;
        BOOL Inverted;
    } Map[] =
    {
        { NSTCS_HASEXPANDOS, TVS_HASBUTTONS, 0, FALSE },
        { NSTCS_HASLINES, TVS_HASLINES, 0, FALSE },
        { NSTCS_SINGLECLICKEXPAND, TVS_SINGLEEXPAND, 0, FALSE },
        { NSTCS_FULLROWSELECT, TVS_FULLROWSELECT, 0, FALSE },
        { NSTCS_SPRINGEXPAND, 0, TVS_EX_NOSINGLECOLLAPSE, TRUE },
        { NSTCS_HORIZONTALSCROLL, TVS_NOHSCROLL, 0, TRUE },
        { NSTCS_ROOTHASEXPANDO, TVS_LINESATROOT, 0, FALSE },
        { NSTCS_SHOWSELECTIONALWAYS, TVS_SHOWSELALWAYS, 0, FALSE },
        { NSTCS_NOINFOTIP, TVS_INFOTIP, 0, TRUE },
        { NSTCS_EVENHEIGHT, TVS_NONEVENHEIGHT, 0, TRUE },
        { NSTCS_RICHTOOLTIP, 0, TVS_EX_RICHTOOLTIP, FALSE },
        { NSTCS_AUTOHSCROLL, 0, TVS_EX_AUTOHSCROLL, FALSE },
        { NSTCS_FADEINOUTEXPANDOS, 0, TVS_EX_FADEINOUTEXPANDOS, FALSE },
    };
    TREE Tree;

    for (UINT i = 0; i < ARRAYSIZE(Map); i++)
    {
        for (UINT Set = 0; Set < 2; Set++)
        {
            BOOL Expected = (!!Set != Map[i].Inverted);

            if (!OpenTree(&Tree, Set ? Map[i].Control : 0, NULL))
                return;

            DWORD Style = GetWindowLongW(Tree.TreeView, GWL_STYLE);
            DWORD ExStyle = (DWORD)SendMessageW(Tree.TreeView, TVM_GETEXTENDEDSTYLE, 0, 0);
            if (Map[i].Style)
            {
                ok(!!(Style & Map[i].Style) == Expected, "Control style 0x%x (%u): 0x%lx\n",
                   Map[i].Control, Set, Style);
            }
            /* Later versions always have the rich tooltip */
            if (Map[i].ExStyle && (!EfLater || Set || Map[i].ExStyle != TVS_EX_RICHTOOLTIP))
            {
                ok(!!(ExStyle & Map[i].ExStyle) == Expected, "Control style 0x%x (%u): 0x%lx\n",
                   Map[i].Control, Set, ExStyle);
            }
            CloseTree(&Tree);
        }
    }

    /* Lines win over full row selection */
    if (!OpenTree(&Tree, NSTCS_HASLINES | NSTCS_FULLROWSELECT, NULL))
        return;

    DWORD Style = GetWindowLongW(Tree.TreeView, GWL_STYLE);
    ok((Style & (TVS_HASLINES | TVS_FULLROWSELECT)) == TVS_HASLINES, "Style is 0x%lx\n", Style);
    CloseTree(&Tree);
}

static
void
Test_RootOptions(void)
{
    TREE Tree;
    CHideOne Filter;

    /* Files only come with the flag for them */
    if (!OpenTree(&Tree, 0, NULL))
        return;
    AddRoot(&Tree, SHCONTF_FOLDERS, ARRAYSIZE(Children), NULL);
    CloseTree(&Tree);

    if (!OpenTree(&Tree, 0, NULL))
        return;
    AddRoot(&Tree, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, ARRAYSIZE(Children) + 1, NULL);
    CloseTree(&Tree);

    if (!OpenTree(&Tree, 0, NULL))
        return;
    AddRoot(&Tree, SHCONTF_FOLDERS, ARRAYSIZE(Children) - 1, &Filter);
    ok(!FindChildItem(&Tree, Children[1]), "The hidden folder is in the tree\n");
    ok(Filter.Asked >= ARRAYSIZE(Children), "The filter was asked %u times\n", Filter.Asked);
    CloseTree(&Tree);
    EF_WAIT(Filter.Refs == 1, TREE_TIMEOUT);
    ok(Filter.Refs == 1, "The filter has %ld references left\n", Filter.Refs);

    /* The children of a hidden root still show up */
    if (!OpenTree(&Tree, 0, NULL))
        return;
    Tree.Root = GetItem(NULL);
    ok_hr(Tree.Tree->AppendRoot(Tree.Root, SHCONTF_FOLDERS, NSTCRS_HIDDEN | NSTCRS_EXPANDED, NULL),
          S_OK);
    EF_WAIT(TreeView_GetCount(Tree.TreeView) >= ARRAYSIZE(Children), TREE_TIMEOUT);
    ok(TreeView_GetCount(Tree.TreeView) >= ARRAYSIZE(Children), "The tree has %u items\n",
       TreeView_GetCount(Tree.TreeView));
    CloseTree(&Tree);
}

static
void
Test_Keyboard(
    _In_ const TREE *Tree,
    _In_ CTreeScript *Script)
{
    HTREEITEM First = FindChildItem(Tree, Children[0]);
    HTREEITEM Second = FindChildItem(Tree, Children[1]);

    TreeView_SelectItem(Tree->TreeView, First);
    Script->Keys = 0;
    Script->KeyResult = S_FALSE;
    SendMessageW(Tree->TreeView, WM_KEYDOWN, VK_DOWN, 0);
    ok_int(Script->Keys, 1);
    ok_int(Script->LastKeyMessage, WM_KEYDOWN);
    ok_int(Script->LastKey, VK_DOWN);
    ok_ptr(TreeView_GetSelection(Tree->TreeView), Second);

    /* A failure keeps the key from the tree */
    Script->KeyResult = E_FAIL;
    SendMessageW(Tree->TreeView, WM_KEYDOWN, VK_UP, 0);
    ok_int(Script->Keys, 2);
    ok_ptr(TreeView_GetSelection(Tree->TreeView), Second);

    Script->KeyResult = S_OK;
    SendMessageW(Tree->TreeView, WM_KEYDOWN, VK_UP, 0);
    ok_ptr(TreeView_GetSelection(Tree->TreeView), First);
}

/* The tree reads the click position from the message queue, so the item goes there instead */
static
LRESULT
WINAPI
ClickItem(
    _In_ const TREE *Tree,
    _In_ HTREEITEM Item)
{
    DWORD Position = GetMessagePos();
    NMHDR Header = { Tree->TreeView, (UINT_PTR)GetDlgCtrlID(Tree->TreeView), (UINT)NM_CLICK };
    POINT Point;
    RECT Rect, Host;

    TreeView_GetItemRect(Tree->TreeView, Item, &Rect, TRUE);
    Point.x = Rect.left + 4;
    Point.y = (Rect.top + Rect.bottom) / 2;
    ClientToScreen(Tree->TreeView, &Point);
    GetWindowRect(Tree->Host, &Host);
    SetWindowPos(Tree->Host, NULL, Host.left + (SHORT)LOWORD(Position) - Point.x,
                 Host.top + (SHORT)HIWORD(Position) - Point.y, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return SendMessageW(Tree->Window, WM_NOTIFY, Header.idFrom, (LPARAM)&Header);
}

static
void
Test_Click(
    _In_ const TREE *Tree,
    _In_ CTreeScript *Script)
{
    HTREEITEM First = FindChildItem(Tree, Children[0]);
    HTREEITEM Second = FindChildItem(Tree, Children[1]);

    TreeView_SelectItem(Tree->TreeView, First);
    Script->Clicks = 0;
    Script->ClickResult = S_OK;
    ok(ClickItem(Tree, Second) == 1, "The click was not taken\n");
    ok_int(Script->Clicks, 1);
    ok_int(Script->LastHit, NSTCEHT_ONITEMLABEL);
    ok_int(Script->LastClick, NSTCECT_LBUTTON);
    ok_wstr(Script->LastItem, Children[1]);
    ok_ptr(TreeView_GetSelection(Tree->TreeView), Second);

    /* S_FALSE leaves the click to the tree view as well */
    Script->ClickResult = S_FALSE;
    ok(ClickItem(Tree, First) == 0, "The click was taken\n");
    ok_ptr(TreeView_GetSelection(Tree->TreeView), First);

    /* A failure stops the selection */
    Script->ClickResult = E_FAIL;
    ok(ClickItem(Tree, Second) == 1, "The click was not taken\n");
    ok_ptr(TreeView_GetSelection(Tree->TreeView), First);
    Script->ClickResult = S_OK;
}

static
void
Test_ToolTip(
    _In_ const TREE *Tree,
    _In_ CTreeScript *Script)
{
    WCHAR Text[128] = L"";
    NMTVGETINFOTIPW Tip = { { Tree->TreeView, 0, (UINT)TVN_GETINFOTIPW } };

    Tip.pszText = Text;
    Tip.cchTextMax = ARRAYSIZE(Text);
    Tip.hItem = FindChildItem(Tree, Children[2]);
    Tip.hdr.idFrom = GetDlgCtrlID(Tree->TreeView);
    TVITEMW Item = { TVIF_PARAM, Tip.hItem };
    SendMessageW(Tree->TreeView, TVM_GETITEMW, 0, (LPARAM)&Item);
    Tip.lParam = Item.lParam;
    SendMessageW(Tree->Window, WM_NOTIFY, Tip.hdr.idFrom, (LPARAM)&Tip);
    ok_int(Script->Tips, 1);
    ok_wstr(Script->LastItem, Children[2]);
    ok_wstr(Text, L"Tip of the client");
}

static
void
Test_CustomDraw(
    _In_ const TREE *Tree,
    _In_ CTreeScript *Script)
{
    HDC Screen = GetDC(NULL);
    HDC Memory = CreateCompatibleDC(Screen);
    HBITMAP Bitmap = CreateCompatibleBitmap(Screen, 600, 400);
    HGDIOBJ Old = SelectObject(Memory, Bitmap);

    Script->Paints = Script->PaintEnds = Script->ItemPaints = Script->ItemPaintEnds = 0;
    SendMessageW(Tree->TreeView, WM_PRINTCLIENT, (WPARAM)Memory, PRF_CLIENT | PRF_ERASEBKGND);
    ok_int(Script->Paints, 1);
    ok_int(Script->PaintEnds, 1);
    ok_int(Script->ItemPaints, 1 + ARRAYSIZE(Children));
    ok_int(Script->ItemPaintEnds, Script->ItemPaints);

    SelectObject(Memory, Old);
    DeleteObject(Bitmap);
    DeleteDC(Memory);
    ReleaseDC(NULL, Screen);
}

static
void
Test_LabelEdit(
    _In_ const TREE *Tree,
    _In_ CTreeScript *Script)
{
    WCHAR OldPath[MAX_PATH], NewPath[MAX_PATH];
    HTREEITEM Item = FindChildItem(Tree, Children[2]);
    HWND Edit;

    PathCombineW(OldPath, RootPath, Children[2]);
    PathCombineW(NewPath, RootPath, L"Renamed");

    /* A hidden tree drops the new name, so the window opens away from the screen */
    SetWindowLongW(Tree->Host, GWL_EXSTYLE, WS_EX_TOOLWINDOW);
    SetWindowPos(Tree->Host, NULL, -5000, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    TreeView_SelectItem(Tree->TreeView, Item);

    Edit = (HWND)SendMessageW(Tree->TreeView, TVM_EDITLABELW, 0, (LPARAM)Item);
    ok(Edit != NULL, "The label cannot be edited\n");
    if (!Edit)
        return;

    ok_int(Script->EditBegins, 1);
    ok_wstr(Script->LastItem, Children[2]);
    SetWindowTextW(Edit, L"Renamed");
    TreeView_EndEditLabelNow(Tree->TreeView, TRUE);
    ok_int(Script->EditEnds, 1);
    ok(PathIsDirectoryW(OldPath), "Cancelling renamed the folder\n");

    Edit = (HWND)SendMessageW(Tree->TreeView, TVM_EDITLABELW, 0, (LPARAM)Item);
    ok(Edit != NULL, "The label cannot be edited again\n");
    if (!Edit)
        return;

    SetWindowTextW(Edit, L"Renamed");
    TreeView_EndEditLabelNow(Tree->TreeView, FALSE);
    ok_int(Script->EditBegins, 2);
    ok_int(Script->EditEnds, 2);
    ok(PathIsDirectoryW(NewPath), "The folder was not renamed\n");
    EF_WAIT(FindChildItem(Tree, L"Renamed"), TREE_TIMEOUT);
    ok(FindChildItem(Tree, L"Renamed") != NULL, "The tree has no renamed item\n");
    ok(!FindChildItem(Tree, Children[2]), "The tree still has the old item\n");

    MoveFileW(NewPath, OldPath);
    SHChangeNotify(SHCNE_RENAMEFOLDER, SHCNF_PATHW | SHCNF_FLUSH, NewPath, OldPath);
    EF_WAIT(FindChildItem(Tree, Children[2]), TREE_TIMEOUT);
    ok(FindChildItem(Tree, Children[2]) != NULL, "The tree missed the name going back\n");
    ShowWindow(Tree->Host, SW_HIDE);
}

static
void
Test_ChangeNotify(
    _In_ const TREE *Tree,
    _In_ CTreeScript *Script)
{
    WCHAR Path[MAX_PATH];
    UINT Added = Script->Added;

    PathCombineW(Path, RootPath, L"Delta");
    CreateDirectoryW(Path, NULL);
    SHChangeNotify(SHCNE_MKDIR, SHCNF_PATHW | SHCNF_FLUSH, Path, NULL);
    EF_WAIT(FindChildItem(Tree, L"Delta"), TREE_TIMEOUT);
    ok(FindChildItem(Tree, L"Delta") != NULL, "The new folder is not in the tree\n");
    EF_WAIT(Script->Added > Added, TREE_TIMEOUT);
    ok_int(Script->Added, Added + 1);

    RemoveDirectoryW(Path);
    SHChangeNotify(SHCNE_RMDIR, SHCNF_PATHW | SHCNF_FLUSH, Path, NULL);
    EF_WAIT(!FindChildItem(Tree, L"Delta"), TREE_TIMEOUT);
    ok(!FindChildItem(Tree, L"Delta"), "The removed folder is still in the tree\n");
    ok_int(CountChildren(Tree), ARRAYSIZE(Children));
}

static
void
Test_Interaction(void)
{
    CTreeScript Script;
    TREE Tree;

    if (!OpenTree(&Tree, NSTCS_HASEXPANDOS, &Script))
        return;

    AddRoot(&Tree, SHCONTF_FOLDERS, ARRAYSIZE(Children), NULL);
    Test_Keyboard(&Tree, &Script);
    Test_Click(&Tree, &Script);
    Test_ToolTip(&Tree, &Script);
    Test_CustomDraw(&Tree, &Script);
    Test_ChangeNotify(&Tree, &Script);
    Test_LabelEdit(&Tree, &Script);
    CloseTree(&Tree);
    ok(Script.Refs == 1, "The client has %ld references left\n", Script.Refs);
}

static
void
Test_CheckBoxes(void)
{
    CTreeScript Script;
    TREE Tree;
    int State = 0;

    if (!OpenTree(&Tree, NSTCS_CHECKBOXES, &Script))
        return;

    AddRoot(&Tree, SHCONTF_FOLDERS, ARRAYSIZE(Children), NULL);
    IShellItem *Item = GetItem(Children[0]);
    HTREEITEM TreeItem = FindChildItem(&Tree, Children[0]);

    /* One is an empty box, two is a checked one */
    ok_hr(Tree.Tree->GetItemCustomState(Item, &State), S_OK);
    ok_int(State, 1);
    ok_hr(Tree.Tree->SetItemCustomState(Item, 2), S_OK);
    ok(TreeView_GetCheckState(Tree.TreeView, TreeItem) == 1, "The box is not checked\n");
    ok_hr(Tree.Tree->SetItemCustomState(Item, 1), S_OK);
    ok(TreeView_GetCheckState(Tree.TreeView, TreeItem) == 0, "The box is checked\n");

    /* S_OK keeps the box as it is when the user changes it */
    TreeView_SelectItem(Tree.TreeView, TreeItem);
    Script.StateChanges = 0;
    Script.StateResult = S_OK;
    SendMessageW(Tree.TreeView, WM_KEYDOWN, VK_SPACE, 0);
    ok_int(Script.StateChanges, 1);
    ok_wstr(Script.LastItem, Children[0]);
    ok_hr(Tree.Tree->GetItemCustomState(Item, &State), S_OK);
    ok_int(State, 1);
    Script.StateResult = S_FALSE;
    SendMessageW(Tree.TreeView, WM_KEYDOWN, VK_SPACE, 0);
    ok_hr(Tree.Tree->GetItemCustomState(Item, &State), S_OK);
    ok_int(State, 2);

    Item->Release();
    CloseTree(&Tree);
}

START_TEST(TreeEvents)
{
    WCHAR Path[MAX_PATH];

    if (!EfStart())
        return;

    GetTempPathW(ARRAYSIZE(Path), Path);
    GetLongPathNameW(Path, Path, ARRAYSIZE(Path));
    wsprintfW(RootPath, L"%sef_events_%lu", Path, GetCurrentProcessId());
    CreateDirectoryW(RootPath, NULL);
    for (UINT i = 0; i < ARRAYSIZE(Children); i++)
    {
        PathCombineW(Path, RootPath, Children[i]);
        CreateDirectoryW(Path, NULL);
    }
    PathCombineW(Path, RootPath, L"File.txt");
    CloseHandle(CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));

    Test_StyleMap();
    Test_RootOptions();
    Test_Interaction();
    Test_CheckBoxes();

    DeleteFileW(Path);
    for (UINT i = 0; i < ARRAYSIZE(Children); i++)
    {
        PathCombineW(Path, RootPath, Children[i]);
        RemoveDirectoryW(Path);
    }
    ok(RemoveDirectoryW(RootPath), "Cannot remove %S, error %lu\n", RootPath, GetLastError());
}

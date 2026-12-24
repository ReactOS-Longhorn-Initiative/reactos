/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     DirectUI markup loading, binding and element inspection
 */

#include <DirectUI.h>
#include <strsafe.h>
#include "frame.h"

static HWNDElement *Root;
static DUIXmlParser *Parser;
static HWND Tree;
static RECT PaneRect;
static BOOL Updating;

static void
ElementName(
    _In_ Element *Node,
    _Out_writes_(Length) PWSTR Name,
    _In_ UINT Length)
{
    WCHAR Id[256] = {};
    if (Node->GetID())
        GetAtomNameW(Node->GetID(), Id, _countof(Id));
    PCWSTR Type = Node->GetClassInfoW()->GetName();
    StringCchPrintfW(Name, Length, L"%s%s%s", Type, *Id ? L"  #" : L"", Id);
}

class CEvents : public IElementListener
{
public:
    void OnListenerAttach(Element *) override {}
    void OnListenerDetach(Element *) override {}

    bool OnListenedPropertyChanging(Element *, const PropertyInfo *, int, Value *, Value *) override
    {
        return true;
    }

    void OnListenedPropertyChanged(
        _In_ Element *Source,
        _In_ const PropertyInfo *Property,
        _In_ int Store,
        _In_opt_ Value *OldValue,
        _In_opt_ Value *NewValue) override
    {
        if (Updating || !Tree)
            return;
        WCHAR Name[300];
        ElementName(Source, Name, _countof(Name));
        LogEvent(L"%s  %s changed", Name, Property->Name);
        PostMessageW(GetParent(Tree), WM_INSPECT_ELEMENT, 0, 0);
    }

    void OnListenedInput(
        _In_ Element *Source,
        _Inout_ InputEvent *Input) override
    {
        if (Source != Input->peTarget || Input->nCode == GMOUSE_MOVE)
            return;
        WCHAR Name[300];
        ElementName(Source, Name, _countof(Name));
        LogEvent(L"%s  input %u/%u", Name, Input->nDevice, Input->nCode);
    }

    void OnListenedEvent(
        _In_ Element *Source,
        _In_ Event *Info) override
    {
        if (Source != Info->peTarget)
            return;
        WCHAR Name[300];
        ElementName(Source, Name, _countof(Name));
        LogEvent(L"%s  event %p", Name, Info->uidType.m_Value);
    }
};

static CEvents Events;

static HTREEITEM
AddNode(
    _In_ Element *Node,
    _In_opt_ HTREEITEM Parent)
{
    WCHAR Name[300];
    ElementName(Node, Name, _countof(Name));
    TVINSERTSTRUCTW Entry = {};
    Entry.hParent = Parent;
    Entry.hInsertAfter = TVI_LAST;
    Entry.item.mask = TVIF_TEXT | TVIF_PARAM;
    Entry.item.pszText = Name;
    Entry.item.lParam = reinterpret_cast<LPARAM>(Node);
    HTREEITEM Item = TreeView_InsertItem(Tree, &Entry);
    Node->AddListener(&Events);

    Value *Snapshot = NULL;
    auto Children = Node->GetChildren(&Snapshot);
    if (Children)
    {
        for (UINT i = 0; i < Children->GetSize(); ++i)
            AddNode(Children->GetItem(i), Item);
        TreeView_Expand(Tree, Item, TVE_EXPAND);
    }
    if (Snapshot)
        Snapshot->Release();
    return Item;
}

void
InspectElement(
    _In_ HWND Properties)
{
    TVITEMW Item = {};
    Item.mask = TVIF_PARAM;
    if (!Root || !Tree || !(Item.hItem = TreeView_GetSelection(Tree)) || !TreeView_GetItem(Tree, &Item))
        return;
    Element *Node = reinterpret_cast<Element *>(Item.lParam);
    WCHAR Name[300], Text[1024];
    ElementName(Node, Name, _countof(Name));
    RECT Rect = {};
    Node->GetRootRelativeBounds(&Rect);
    Value *Content = NULL;
    PCWSTR Caption = Node->GetContentString(&Content);
    StringCchPrintfW(Text, _countof(Text),
                     L"%s\r\nPosition   %ld, %ld     Size   %ld x %ld\r\nVisible   %s\r\nContent   %s",
                     Name, Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top,
                     Node->GetVisible() ? L"Yes" : L"No", Caption ? Caption : L"");
    SetWindowTextW(Properties, Text);
    if (Content)
        Content->Release();
}

static void
WINAPI
ParseError(
    _In_ PCWSTR Error,
    _In_opt_ PCWSTR Detail,
    _In_ int Line,
    _In_opt_ void *Context)
{
    LogEvent(L"Line %d  %s %s", Line, Error, Detail ? Detail : L"");
}

static HRESULT
ReadXml(
    _In_ PCWSTR Path,
    _In_ DUIXmlParser *Reader)
{
    HANDLE File = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    LARGE_INTEGER Length;
    HRESULT hr = S_OK;
    if (!GetFileSizeEx(File, &Length))
        hr = HRESULT_FROM_WIN32(GetLastError());
    else if (!Length.QuadPart || Length.QuadPart > 4 * 1024 * 1024)
        hr = E_INVALIDARG;
    DWORD Bytes = SUCCEEDED(hr) ? Length.LowPart : 0;
    char *Data = NULL;
    if (SUCCEEDED(hr))
    {
        Data = static_cast<char *>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Bytes + sizeof(WCHAR)));
        DWORD Read;
        if (!Data)
            hr = E_OUTOFMEMORY;
        else if (!ReadFile(File, Data, Bytes, &Read, NULL))
            hr = HRESULT_FROM_WIN32(GetLastError());
        else if (Read != Bytes)
            hr = HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
    }
    CloseHandle(File);
    if (SUCCEEDED(hr))
    {
        HINSTANCE Instance = GetModuleHandleW(NULL);
        if (Bytes >= 2 && Data[0] == '\xff' && Data[1] == '\xfe')
        {
            hr = (Bytes & 1) ? E_INVALIDARG :
                 Reader->SetXML(reinterpret_cast<PCWSTR>(Data + 2), Instance, Instance);
        }
        else
        {
            PWSTR Text = static_cast<PWSTR>(HeapAlloc(GetProcessHeap(), 0, (Bytes + 1) * sizeof(WCHAR)));
            if (!Text)
                hr = E_OUTOFMEMORY;
            else
            {
                int Count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Data, Bytes, Text, Bytes);
                Text[Count] = 0;
                hr = Count ? Reader->SetXML(Text + (Text[0] == 0xfeff), Instance, Instance) :
                             HRESULT_FROM_WIN32(GetLastError());
                HeapFree(GetProcessHeap(), 0, Text);
            }
        }
    }
    if (Data)
        HeapFree(GetProcessHeap(), 0, Data);
    return hr;
}

static void
ReleasePane(
    _In_opt_ HWNDElement *ElementRoot,
    _In_opt_ DUIXmlParser *Reader)
{
    if (ElementRoot)
    {
        HWND Window = ElementRoot->GetHWND();
        ElementRoot->Destroy(false);
        if (IsWindow(Window))
            DestroyWindow(Window);
    }
    if (Reader)
        Reader->Destroy();
}

void ClosePane()
{
    if (Tree)
        TreeView_DeleteAllItems(Tree);
    Tree = NULL;
    ReleasePane(Root, Parser);
    Root = NULL;
    Parser = NULL;
}

void
SetPaneBounds(
    _In_ const RECT *Bounds)
{
    PaneRect = *Bounds;
    if (!Root)
        return;
    int Width = Bounds->right - Bounds->left;
    int Height = Bounds->bottom - Bounds->top;
    Updating = TRUE;
    Root->SetWidth(Width);
    Root->SetHeight(Height);
    MoveWindow(Root->GetHWND(), Bounds->left, Bounds->top, Width, Height, TRUE);
    Root->PerformLayout(Width, Height);
    InvalidateRect(Root->GetHWND(), NULL, FALSE);
    Updating = FALSE;
}

HRESULT
LoadPane(
    _In_ HWND Parent,
    _In_ HWND NewTree,
    _In_opt_ PCWSTR File,
    _In_ PCWSTR Resource)
{
    HINSTANCE Instance = GetModuleHandleW(NULL);
    DUIXmlParser *Reader = NULL;
    Element *Substitute = NULL, *Created = NULL;
    ULONG Cookie = 0;
    HRESULT hr = DUIXmlParser::Create(&Reader, NULL, NULL, ParseError, NULL);
    if (SUCCEEDED(hr))
        hr = File ? ReadXml(File, Reader) : Reader->SetXMLFromResource(101, Instance, Instance);
    if (SUCCEEDED(hr))
        hr = HWNDElement::Create(Parent, true, 0, NULL, &Cookie, &Substitute);
    if (SUCCEEDED(hr))
    {
        hr = Reader->CreateElement(Resource, Substitute, NULL, NULL, &Created);
        Substitute->EndDefer(Cookie);
        if (SUCCEEDED(hr) && Created != Substitute)
            hr = E_FAIL;
    }
    if (FAILED(hr))
    {
        ReleasePane(static_cast<HWNDElement *>(Substitute), Reader);
        return hr;
    }

    ClosePane();
    Tree = NewTree;
    Parser = Reader;
    Root = static_cast<HWNDElement *>(Created);
    Root->SetVisible(true);
    SetPaneBounds(&PaneRect);
    TreeView_SelectItem(Tree, AddNode(Root, TVI_ROOT));
    return S_OK;
}

static Element *
FindBinding(
    _In_ PCWSTR Name)
{
    ATOM Id = StrToID(Name);
    return Root && Id ? Root->FindDescendent(Id) : NULL;
}

void
ShowDetails(
    _In_ const DETAILS *Details)
{
    if (!Root)
        return;
    struct
    {
        PCWSTR Name;
        PCWSTR Text;
    } Bindings[] =
    {
        { L"Title", Details->Title },
        { L"Selection", Details->Selection },
        { L"Type", Details->Type },
        { L"Location", Details->Location },
        { L"Size", Details->Size },
        { L"Modified", Details->Modified }
    };
    Updating = TRUE;
    for (const auto &Binding : Bindings)
    {
        Element *Node = FindBinding(Binding.Name);
        if (Node)
            Node->SetContentString(Binding.Text);
    }
    Updating = FALSE;
    SetPaneBounds(&PaneRect);
}

BOOL
CheckPane(
    _In_ const DETAILS *Details)
{
    Element *Title = FindBinding(L"Title");
    Element *Selection = FindBinding(L"Selection");
    if (!Title || !Selection)
        return FALSE;
    RECT Bounds;
    return SUCCEEDED(Title->GetRootRelativeBounds(&Bounds)) && !IsRectEmpty(&Bounds) &&
           !lstrcmpW(Title->GetContentString(NULL), Details->Title) &&
           !lstrcmpW(Selection->GetContentString(NULL), Details->Selection);
}

HRESULT StartDirectUI()
{
    HRESULT hr = InitProcessPriv(ROSUI_VERSION_WIN7, NULL, FALSE, false);
    if (FAILED(hr))
        return hr;
    hr = InitThread(0);
    if (SUCCEEDED(hr))
    {
        hr = RegisterAllControls();
        if (SUCCEEDED(hr))
            return S_OK;
        UnInitThread();
    }
    UnInitProcessPriv(NULL);
    return hr;
}

void StopDirectUI()
{
    UnInitThread();
    UnInitProcessPriv(NULL);
}

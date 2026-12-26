/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     DirectUI markup loading, binding and element inspection
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <DirectUI.h>
#include <strsafe.h>
#include "frame.h"
#include <preview.h>

static HWNDElement *Root;
static Element *Preview;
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
    void OnListenerDetach(_In_ Element *Source) override
    {
        if (Preview != Source)
            return;
        Preview = NULL;
        if (Tree)
            TreeView_DeleteAllItems(Tree);
    }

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
    _In_opt_ HTREEITEM Parent,
    _In_ bool Listen = true)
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
    if (Listen)
        Node->AddListener(&Events);

    Value *Snapshot = NULL;
    auto Children = Node->GetChildren(&Snapshot);
    if (Children)
    {
        for (UINT i = 0; i < Children->GetSize(); ++i)
            AddNode(Children->GetItem(i), Item, Listen);
        TreeView_Expand(Tree, Item, TVE_EXPAND);
    }
    if (Snapshot)
        Snapshot->Release();
    return Item;
}

static Element *
GetPreview(
    _In_ HWND FrameWindow)
{
    for (HWND Child = GetWindow(FrameWindow, GW_CHILD); Child; Child = GetWindow(Child, GW_HWNDNEXT))
    {
        HWNDElement *Host = HWNDElement::FromHWND(Child);
        if (!Host)
            continue;
        Element *Pane = FindLayoutElement(Host, L"PreviewContainer");
        if (Pane && Pane->GetVisible())
            return Pane;
    }
    return NULL;
}

BOOL
InspectPreview(
    _In_ HWND FrameWindow)
{
    if (!Tree || !Root)
        return FALSE;
    Element *Pane = GetPreview(FrameWindow);
    if (Pane == Preview && TreeView_GetCount(Tree))
        return Pane != NULL;

    if (Preview)
        Preview->RemoveListener(&Events);
    Preview = Pane;
    TreeView_DeleteAllItems(Tree);
    ShowWindow(Root->GetHWND(), Pane ? SW_HIDE : SW_SHOWNA);
    if (Pane)
        Pane->AddListener(&Events);
    TreeView_SelectItem(Tree, AddNode(Pane ? Pane : Root, TVI_ROOT, false));
    return Pane != NULL;
}

BOOL
CheckPreviewBounds(
    _In_ HWND FrameWindow,
    _In_ HWND View,
    _In_ BOOL Photo)
{
    Element *Pane = GetPreview(FrameWindow);
    RECT Bounds, Client, PreviewRect;
    if (!Pane || !GetClientRect(FrameWindow, &Client) || !GetWindowRect(View, &Bounds) ||
        FAILED(Pane->GetRootRelativeBounds(&PreviewRect)))
        return FALSE;
    MapWindowPoints(NULL, FrameWindow, reinterpret_cast<POINT *>(&Bounds), 2);
    int Height = PreviewRect.bottom - PreviewRect.top;
    BOOL Pass = !IsRectEmpty(&Bounds) && Bounds.left == 0 && Bounds.top == 0 &&
                Bounds.right == Client.right && Bounds.bottom == PreviewRect.top &&
                PreviewRect.left == 0 && PreviewRect.right == Client.right &&
                PreviewRect.bottom == Client.bottom && Height == Pane->GetHeight() &&
                !!FindLayoutElement(Pane, L"Type") == !Photo;
    LogEvent(L"%s preview  height %d  view bottom %ld  %s", Photo ? L"Pictures" : L"Documents",
             Height, Bounds.bottom, Pass ? L"PASS" : L"FAIL");
    return Pass;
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

HRESULT
ReadXmlFile(
    _In_ PCWSTR Path,
    _Outptr_ PWSTR *Markup)
{
    *Markup = NULL;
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
        PWSTR Text = static_cast<PWSTR>(CoTaskMemAlloc((Bytes + 1) * sizeof(*Text)));
        if (!Text)
            hr = E_OUTOFMEMORY;
        else if (Bytes >= 2 && Data[0] == '\xff' && Data[1] == '\xfe')
        {
            if (Bytes & 1)
                hr = E_INVALIDARG;
            else
                CopyMemory(Text, Data + 2, Bytes);
        }
        else
        {
            int Count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Data, Bytes, Text, Bytes);
            if (!Count)
                hr = HRESULT_FROM_WIN32(GetLastError());
            else
            {
                Text[Count] = UNICODE_NULL;
                if (Text[0] == 0xfeff)
                    MoveMemory(Text, Text + 1, Count * sizeof(*Text));
            }
        }
        if (SUCCEEDED(hr))
            *Markup = Text;
        else
            CoTaskMemFree(Text);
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
    if (Preview)
    {
        Preview->RemoveListener(&Events);
        Preview = NULL;
    }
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
    if (!Root || Preview)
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
    {
        if (File)
        {
            PWSTR Text;
            hr = ReadXmlFile(File, &Text);
            if (SUCCEEDED(hr))
            {
                hr = Reader->SetXML(Text, Instance, Instance);
                CoTaskMemFree(Text);
            }
        }
        else
            hr = Reader->SetXMLFromResource(101, Instance, Instance);
    }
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

BOOL
CheckPendingPreview(
    _In_ PCWSTR Expected)
{
    if (!Preview)
        return FALSE;
    Element *Title = FindLayoutElement(Preview, L"Title");
    Element *Details = FindLayoutElement(Preview, L"Details");
    Element *Image = FindLayoutElement(Preview, L"PreviewThumbnail");
    if (!Title || !Details || !Image)
        return FALSE;

    Value *Content = Image->GetValue(Element::ContentProp, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    BOOL Graphic = Content && Content->GetType() == static_cast<int>(ValueType::Graphic);
    if (Content)
        Content->Release();
    PCWSTR Summary = Details->GetContentString(NULL);
    return !Graphic && (!Summary || !*Summary) && !lstrcmpW(Title->GetContentString(NULL), Expected);
}

BOOL
CheckEditorBounds(
    _In_ HWND Dialog)
{
    Element *Slot = Preview ? FindLayoutElement(Preview, L"PropertyEditor") : NULL;
    Element *Metadata = Preview ? FindLayoutElement(Preview, L"PreviewMetadata") : NULL;
    RECT Space, Text, Bounds;
    if (!Slot || !Metadata || FAILED(Slot->GetRootRelativeBounds(&Space)) ||
        FAILED(Metadata->GetRootRelativeBounds(&Text)) || !GetWindowRect(Dialog, &Bounds))
        return FALSE;

    MapWindowPoints(NULL, GetParent(Dialog), reinterpret_cast<POINT *>(&Bounds), 2);
    BOOL Pass = !IsRectEmpty(&Bounds) && Bounds.left >= Space.left && Bounds.top >= Space.top &&
                Bounds.right <= Space.right && Bounds.bottom <= Space.bottom && !IsRectEmpty(&Text) &&
                (Bounds.left >= Text.right || Bounds.right <= Text.left);
    LogEvent(L"Property editor bounds  %ld x %ld  %s", Bounds.right - Bounds.left, Bounds.bottom - Bounds.top,
             Pass ? L"PASS" : L"FAIL");
    return Pass;
}

BOOL
CheckPreviewSelection(
    _In_ const DETAILS *Data,
    _In_ BOOL Photo,
    _In_opt_ const SIZE *Original)
{
    if (!Preview)
        return FALSE;
    Element *Title = FindLayoutElement(Preview, L"Title");
    Element *Details = FindLayoutElement(Preview, L"Details");
    Element *Image = FindLayoutElement(Preview, L"PreviewThumbnail");
    if (!Title || !Details || !Image)
        return FALSE;

    PCWSTR Caption = Title->GetContentString(NULL);
    PCWSTR Summary = Details->GetContentString(NULL);
    Value *Content = Image->GetValue(Element::ContentProp, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    BOOL Graphic = Content && Content->GetType() == static_cast<int>(ValueType::Graphic);
    BOOL Pass = Caption && *Caption;
    if (Data->Count == 1)
    {
        Pass = Pass && !lstrcmpW(Caption, Data->Title) && Summary && *Summary && Graphic;
        if (Pass && !Photo)
        {
            SIZE Size = Image->GetContentSize(256, 256, NULL);
            Pass = Content->GetGraphicKind() == ROSUI_GRAPHIC_KIND_ICON &&
                   Size.cx > GetSystemMetrics(SM_CXSMICON) && Size.cy > GetSystemMetrics(SM_CYSMICON);
            LogEvent(L"Document icon  %ld x %ld", Size.cx, Size.cy);
        }
        if (Pass && Photo)
        {
            BITMAP Bitmap = {};
            SIZE Size = Original ? *Original : SIZE{ 2, 1 };
            WCHAR Dimensions[64];
            StringCchPrintfW(Dimensions, _countof(Dimensions), L"%ld \x00d7 %ld", Size.cx, Size.cy);
            Pass = Content->GetGraphicKind() == ROSUI_GRAPHIC_KIND_BITMAP &&
                   GetObjectW(Content->GetBitmap(), sizeof(Bitmap), &Bitmap) && wcsstr(Summary, Dimensions);
            if (Original)
            {
                LONG Edge = Bitmap.bmWidth > Bitmap.bmHeight ? Bitmap.bmWidth : Bitmap.bmHeight;
                LONG Longest = Size.cx > Size.cy ? Size.cx : Size.cy;
                Pass = Pass && Edge > 1 && Edge <= 256 &&
                       Bitmap.bmWidth == MulDiv(Size.cx, Edge, Longest) &&
                       Bitmap.bmHeight == MulDiv(Size.cy, Edge, Longest);
            }
            else
                Pass = Pass && Bitmap.bmWidth == 2 && Bitmap.bmHeight == 1;
        }
    }
    else if (!Data->Count)
        Pass = Pass && !lstrcmpW(Caption, Data->Title) && Summary && *Summary;
    else
        Pass = Pass && !Graphic;
    if (Content)
        Content->Release();
    LogEvent(L"Preview for %lu selected  %s  %s  %s", Data->Count, Caption, Summary, Pass ? L"PASS" : L"FAIL");
    return Pass;
}

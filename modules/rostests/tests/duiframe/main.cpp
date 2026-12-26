/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Standalone shell view and DirectUI pane test window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include <strsafe.h>
#include "frame.h"
#include "browser.h"
#include "../shresdef.h"

enum
{
    ID_UP = 100,
    ID_GO,
    ID_NONE,
    ID_ONE,
    ID_TWO,
    ID_OPEN,
    ID_RELOAD,
    ID_RESET,
    ID_PREVIEW,
    ID_WATCH,
    ID_TEST
};

static HWND Frame, Address, Tree, Properties, Events, Status, XmlName;
static HWND PreviewButton, Up, Go, None, One, Two, OpenXml, Reload, Reset, TreeTitle, PropTitle, EventsTitle;
static HFONT Font;
static CBrowser *Browser;
static BOOL Registered, FramePreview, ExplicitPane, FilePreview;
static RECT ViewRect, Divider;
static int PaneHeight;
static WCHAR FolderPath[MAX_PATH], XmlFile[MAX_PATH], LayoutFile[MAX_PATH];
static PCWSTR Resource = L"DetailsPane";
static WIN32_FILE_ATTRIBUTE_DATA Watched, LayoutWatched;
static UINT LoadCount;
static HRESULT LoadResult;
static DETAILS Selection;
static BOOL Testing, Stress, InTestStep;
static HANDLE TestLog = INVALID_HANDLE_VALUE;
static int LastCount = -1;
static int Scale = 96;

void
LogEvent(
    _In_z_ PCWSTR Format, ...)
{
    WCHAR Message[640];
    va_list Args;
    va_start(Args, Format);
    StringCchVPrintfW(Message, _countof(Message), Format, Args);
    va_end(Args);
    // Keep the event list out of the stress measurements.
    if (Events && !Stress)
    {
        if (SendMessageW(Events, LB_GETCOUNT, 0, 0) >= 200)
            SendMessageW(Events, LB_DELETESTRING, 0, 0);
        LRESULT Index = SendMessageW(Events, LB_ADDSTRING, 0, (LPARAM)Message);
        SendMessageW(Events, LB_SETTOPINDEX, Index, 0);
    }
    if (TestLog != INVALID_HANDLE_VALUE)
    {
        char Line[2048];
        DWORD Written;
        int Length = WideCharToMultiByte(CP_UTF8, 0, Message, -1, Line, sizeof(Line), NULL, NULL);
        if (Length)
            WriteFile(TestLog, Line, Length - 1, &Written, NULL);
        WriteFile(TestLog, "\r\n", 2, &Written, NULL);
        FlushFileBuffers(TestLog);
    }
}

static void
Report(
    _In_ PCWSTR Action,
    _In_ HRESULT Result)
{
    WCHAR Text[400];
    if (FAILED(Result))
        StringCchPrintfW(Text, _countof(Text), L"%s failed (0x%08lX)", Action, Result);
    else
        StringCchCopyW(Text, _countof(Text), Action);
    SetWindowTextW(Status, Text);
    LogEvent(L"%s", Text);
}

static int
Pixels(
    _In_ int Value)
{
    return MulDiv(Value, Scale, 96);
}

static HWND
Control(
    _In_ PCWSTR Class,
    _In_ PCWSTR Text,
    _In_ DWORD Style,
    _In_ UINT Id = 0,
    _In_ DWORD ExStyle = 0)
{
    HWND Window = CreateWindowExW(ExStyle, Class, Text, WS_CHILD | WS_VISIBLE | Style,
                                  0, 0, 0, 0, Frame, (HMENU)(UINT_PTR)Id, GetModuleHandleW(NULL), NULL);
    SendMessageW(Window, WM_SETFONT, (WPARAM)Font, FALSE);
    return Window;
}

static HWND
Button(
    _In_ PCWSTR Label,
    _In_ UINT Id)
{
    return Control(L"BUTTON", Label, WS_TABSTOP | BS_PUSHBUTTON, Id);
}

static void CreateControls()
{
    NONCLIENTMETRICSW Metrics = { sizeof(Metrics) };
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0))
        Font = CreateFontIndirectW(&Metrics.lfMessageFont);

    Up = Button(L"&Up", ID_UP);
    Address = Control(L"EDIT", FolderPath, WS_TABSTOP | ES_AUTOHSCROLL, 0, WS_EX_CLIENTEDGE);
    Go = Button(L"&Go", ID_GO);
    None = Button(L"&None", ID_NONE);
    One = Button(L"&One item", ID_ONE);
    Two = Button(L"&Two items", ID_TWO);
    OpenXml = Button(L"Open &XML...", ID_OPEN);
    Reload = Button(L"&Reload (F5)", ID_RELOAD);
    Reset = Button(L"&Default", ID_RESET);
    PreviewButton = Control(L"BUTTON", L"&Preview", WS_TABSTOP | BS_CHECKBOX | BS_PUSHLIKE, ID_PREVIEW);
    XmlName = Control(L"STATIC", L"", SS_CENTERIMAGE | SS_PATHELLIPSIS | SS_NOPREFIX);
    TreeTitle = Control(L"STATIC", L"Element tree", SS_CENTERIMAGE);
    Tree = Control(WC_TREEVIEWW, L"", WS_TABSTOP | TVS_HASLINES | TVS_HASBUTTONS |
                   TVS_LINESATROOT | TVS_SHOWSELALWAYS, 0, WS_EX_CLIENTEDGE);
    PropTitle = Control(L"STATIC", L"Properties", SS_CENTERIMAGE);
    Properties = Control(L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 0, WS_EX_CLIENTEDGE);
    EventsTitle = Control(L"STATIC", L"Events", SS_CENTERIMAGE);
    Events = Control(L"LISTBOX", L"", WS_VSCROLL | WS_HSCROLL | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                     0, WS_EX_CLIENTEDGE);
    SendMessageW(Events, LB_SETHORIZONTALEXTENT, Pixels(1200), 0);
    Status = Control(L"STATIC", L"", SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX);
}

static void
Layout(
    _In_ int Width,
    _In_ int Height)
{
    int Pad = Pixels(10), Gap = Pixels(5), Row = Pixels(26);
    int Right = Width - Pad;
    int Split = Right - min(Pixels(380), Width / 3);
    int LeftEnd = Split - Pad;
    int Top = Pad + Row + Gap;
    int Body = Top + Row + Pad;
    int Bottom = Height - Row - Gap;
    int Requested = PaneHeight ? PaneHeight : Pixels(124);
    int PaneTop = FramePreview ? Bottom + Gap : max(Body + Pixels(76), Bottom - Requested);
    int Middle = Body + (Bottom - Body) * 43 / 100;
    int LogTop = Middle + Row + Pixels(96);

    MoveWindow(Up, Pad, Pad, Pixels(48), Row, TRUE);
    MoveWindow(Address, Pad + Pixels(53), Pad, LeftEnd - Pad - Pixels(106), Row, TRUE);
    MoveWindow(Go, LeftEnd - Pixels(48), Pad, Pixels(48), Row, TRUE);
    int ButtonWidth = (Right - Split - 2 * Gap) / 3;
    MoveWindow(None, Split, Pad, ButtonWidth, Row, TRUE);
    MoveWindow(One, Split + ButtonWidth + Gap, Pad, ButtonWidth, Row, TRUE);
    MoveWindow(Two, Right - ButtonWidth, Pad, ButtonWidth, Row, TRUE);
    MoveWindow(OpenXml, Pad, Top, Pixels(96), Row, TRUE);
    MoveWindow(Reload, Pad + Pixels(101), Top, Pixels(96), Row, TRUE);
    MoveWindow(Reset, Pad + Pixels(202), Top, Pixels(72), Row, TRUE);
    MoveWindow(PreviewButton, Pad + Pixels(279), Top, Pixels(78), Row, TRUE);
    MoveWindow(XmlName, Pad + Pixels(367), Top, Right - Pad - Pixels(367), Row, TRUE);

    SetRect(&ViewRect, Pad, Body, LeftEnd, PaneTop - Gap);
    Browser->Resize(&ViewRect);
    if (FramePreview)
        SetRectEmpty(&Divider);
    else
        SetRect(&Divider, Pad, ViewRect.bottom, LeftEnd, PaneTop);
    RECT Pane = { Pad, PaneTop, LeftEnd, Bottom };
    if (!FramePreview)
        SetPaneBounds(&Pane);
    MoveWindow(TreeTitle, Split, Body, Right - Split, Row, TRUE);
    MoveWindow(Tree, Split, Body + Row, Right - Split, Middle - Body - Row, TRUE);
    MoveWindow(PropTitle, Split, Middle, Right - Split, Row, TRUE);
    MoveWindow(Properties, Split, Middle + Row, Right - Split, LogTop - Middle - Row, TRUE);
    MoveWindow(EventsTitle, Split, LogTop, Right - Split, Row, TRUE);
    MoveWindow(Events, Split, LogTop + Row, Right - Split, Bottom - LogTop - Row, TRUE);
    MoveWindow(Status, Pad, Bottom + Gap, Right - Pad, Row, TRUE);
    InspectElement(Properties);
}

static void UpdateInspector()
{
    FramePreview = InspectPreview(Browser->FrameWindow());
    RECT Client;
    GetClientRect(Frame, &Client);
    Layout(Client.right, Client.bottom);
    SetWindowTextW(XmlName, FramePreview ? L"Folder preview" :
                   *XmlFile ? XmlFile : L"Embedded Details Pane");
}

static HRESULT
RefreshSelection(
    _In_ BOOL Force = FALSE)
{
    DETAILS Data;
    HRESULT hr = Browser->ReadSelection(&Data, !FramePreview);
    if (Data.Count > 1)
        StringCchCopyW(Data.Location, _countof(Data.Location), FolderPath);
    LastCount = Browser->Count();
    EnableWindow(One, LastCount > 0);
    EnableWindow(Two, LastCount > 1);
    if (Force || (FramePreview && Data.Count > 1) || memcmp(&Data, &Selection, sizeof(Data)))
    {
        Selection = Data;
        if (FramePreview || FilePreview)
            Browser->UpdatePreview();
        if (!FramePreview)
            ShowDetails(&Selection);
        InspectElement(Properties);
        LogEvent(L"%s  %s", Data.Selection, Data.Title);
    }
    if (FAILED(hr))
        Report(L"Read selection", hr);
    return hr;
}

static HRESULT
Navigate(
    _In_ PCWSTR Path)
{
    WCHAR Full[MAX_PATH];
    DWORD Length = GetFullPathNameW(Path, _countof(Full), Full, NULL);
    HRESULT hr = (!Length || Length >= _countof(Full) || !PathIsDirectoryW(Full)) ?
                 HRESULT_FROM_WIN32(ERROR_DIRECTORY) : Browser->Open(Full);
    if (FAILED(hr))
    {
        Report(L"Open folder", hr);
        return hr;
    }
    StringCchCopyW(FolderPath, _countof(FolderPath), Full);
    SetWindowTextW(Address, FolderPath);
    EnableWindow(Up, !PathIsRootW(FolderPath));
    Report(FolderPath, S_OK);
    UpdateInspector();
    RefreshSelection();
    return S_OK;
}

static BOOL
XmlChanged(
    _In_ PCWSTR Path,
    _In_ const WIN32_FILE_ATTRIBUTE_DATA *Previous)
{
    WIN32_FILE_ATTRIBUTE_DATA Data = {};
    GetFileAttributesExW(Path, GetFileExInfoStandard, &Data);
    return CompareFileTime(&Previous->ftLastWriteTime, &Data.ftLastWriteTime) ||
           Previous->nFileSizeLow != Data.nFileSizeLow || Previous->nFileSizeHigh != Data.nFileSizeHigh;
}

static HRESULT ReloadLayout()
{
    ZeroMemory(&LayoutWatched, sizeof(LayoutWatched));
    GetFileAttributesExW(LayoutFile, GetFileExInfoStandard, &LayoutWatched);
    HRESULT hr = Browser->LoadLayout(LayoutFile);
    if (SUCCEEDED(hr))
    {
        UpdateInspector();
        if (!FramePreview)
            RefreshSelection(TRUE);
    }
    Report(SUCCEEDED(hr) ? L"Loaded folder layout" : L"Load folder layout", hr);
    return hr;
}

static HRESULT ReloadXml()
{
    ++LoadCount;
    ZeroMemory(&Watched, sizeof(Watched));
    if (*XmlFile)
        GetFileAttributesExW(XmlFile, GetFileExInfoStandard, &Watched);
    SetWindowTextW(XmlName, *XmlFile ? XmlFile : L"Embedded Details Pane");
    HRESULT hr = LoadPane(Frame, Tree, *XmlFile ? XmlFile : NULL, Resource);
    if (SUCCEEDED(hr))
        hr = Browser->SetExternalPane(ExplicitPane);
    LoadResult = hr;
    if (SUCCEEDED(hr))
    {
        UpdateInspector();
        if (!FramePreview)
            RefreshSelection(TRUE);
        InspectElement(Properties);
        Report(*XmlFile ? L"Watching XML for changes" : L"Loaded embedded Details Pane", hr);
    }
    else
        Report(L"Load XML", hr);
    return hr;
}

static void
Command(
    _In_ UINT Id)
{
    WCHAR Path[MAX_PATH];
    switch (Id)
    {
        case ID_UP:
            StringCchCopyW(Path, _countof(Path), FolderPath);
            if (PathRemoveFileSpecW(Path))
                Navigate(Path);
            break;
        case ID_GO:
            GetWindowTextW(Address, Path, _countof(Path));
            Navigate(Path);
            break;
        case ID_NONE:
        case ID_ONE:
        case ID_TWO:
        {
            HRESULT hr = Browser->Select(Id - ID_NONE);
            if (FAILED(hr))
                Report(L"Set selection", hr);
            else
                RefreshSelection();
            break;
        }
        case ID_PREVIEW:
        {
            HRESULT hr = Browser->SetFilePreview(!FilePreview);
            if (SUCCEEDED(hr))
            {
                FilePreview = !FilePreview;
                SendMessageW(PreviewButton, BM_SETCHECK, FilePreview ? BST_CHECKED : BST_UNCHECKED, 0);
                UpdateInspector();
            }
            Report(FilePreview ? L"Show preview pane" : L"Hide preview pane", hr);
            break;
        }
        case ID_OPEN:
        {
            OPENFILENAMEW Dialog = { sizeof(Dialog) };
            Dialog.hwndOwner = Frame;
            Dialog.lpstrFilter = L"DirectUI markup\0*.xml;*.duixml\0All files\0*.*\0";
            Dialog.lpstrFile = Path;
            Dialog.nMaxFile = _countof(Path);
            Dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
            Path[0] = 0;
            if (GetOpenFileNameW(&Dialog))
            {
                ExplicitPane = TRUE;
                StringCchCopyW(XmlFile, _countof(XmlFile), Path);
                ReloadXml();
            }
            break;
        }
        case ID_RESET:
            ExplicitPane = FALSE;
            XmlFile[0] = 0;
            Resource = L"DetailsPane";
            ReloadXml();
            break;
        case ID_RELOAD:
            ReloadXml();
            if (*LayoutFile)
                ReloadLayout();
            break;
    }
}

static WCHAR TestDir[MAX_PATH], TestFiles[2][MAX_PATH], TestXml[MAX_PATH];
static const CHAR TestLayout[] =
    "<duixml><element resid=\"FolderLayout\" layout=\"BorderLayout()\" "
    "padding=\"rect(4rp,30rp,0rp,0rp)\"><element layoutpos=\"client\" "
    "id=\"Atom(clientviewhost)\"/></element></duixml>";

static BOOL
WriteTestXml(
    _In_ PCSTR Text)
{
    HANDLE File = CreateFileW(TestXml, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING, 0, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return FALSE;
    DWORD Written, Length = lstrlenA(Text);
    BOOL Success = WriteFile(File, Text, Length, &Written, NULL);
    CloseHandle(File);
    return Success && Written == Length;
}

static BOOL StartTest()
{
    WCHAR Temp[MAX_PATH], Path[MAX_PATH];
    DWORD Length = GetTempPathW(_countof(Temp), Temp);
    if (!Length || Length >= _countof(Temp) || !PathCombineW(Path, Temp, L"duiframe-test.log"))
        return FALSE;
    TestLog = CreateFileW(Path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (TestLog == INVALID_HANDLE_VALUE)
        return FALSE;
    LogEvent(L"Starting DirectUI frame test");
    if (!GetTempFileNameW(Temp, L"xml", 0, TestXml))
        return FALSE;
    if (!GetTempFileNameW(Temp, L"dui", 0, Path) || !DeleteFileW(Path) || !CreateDirectoryW(Path, NULL))
        return FALSE;
    StringCchCopyW(TestDir, _countof(TestDir), Path);
    StringCchCopyW(FolderPath, _countof(FolderPath), Path);
    for (UINT i = 0; i < _countof(TestFiles); ++i)
    {
        if (!PathCombineW(Path, TestDir, i ? L"Bravo.txt" : L"Alpha.txt"))
            return FALSE;
        HANDLE File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        if (File == INVALID_HANDLE_VALUE)
            return FALSE;
        StringCchCopyW(TestFiles[i], _countof(TestFiles[i]), Path);
        DWORD Written;
        BOOL Result = WriteFile(File, "abc", 2 + i, &Written, NULL);
        CloseHandle(File);
        if (!Result || Written != 2 + i)
            return FALSE;
    }
    return TRUE;
}

static WCHAR PreviewDir[MAX_PATH], PreviewIni[MAX_PATH], PreviewFiles[2][MAX_PATH];

static void ClearPreviewFolder()
{
    if (!*PreviewDir)
        return;
    SetFileAttributesW(PreviewDir, FILE_ATTRIBUTE_NORMAL);
    for (auto &Path : PreviewFiles)
    {
        if (*Path)
            DeleteFileW(Path);
        *Path = UNICODE_NULL;
    }
    if (*PreviewIni)
        DeleteFileW(PreviewIni);
    RemoveDirectoryW(PreviewDir);
    *PreviewDir = *PreviewIni = UNICODE_NULL;
}

static BOOL
WriteTestBitmap(
    _In_ PCWSTR Path,
    _In_ SIZE Size)
{
    BITMAPFILEHEADER File = {};
    BITMAPINFOHEADER Info = {};
    DWORD Pixels[4096];
    for (UINT i = 0; i < _countof(Pixels); ++i)
        Pixels[i] = i & 1 ? 0x007c3a20 : 0x001859bd;
    DWORD Remaining = Size.cx * Size.cy * sizeof(*Pixels);
    File.bfType = 0x4d42;
    File.bfOffBits = sizeof(File) + sizeof(Info);
    File.bfSize = File.bfOffBits + Remaining;
    Info.biSize = sizeof(Info);
    Info.biWidth = Size.cx;
    Info.biHeight = Size.cy;
    Info.biPlanes = 1;
    Info.biBitCount = 32;

    HANDLE Output = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    if (Output == INVALID_HANDLE_VALUE)
        return FALSE;
    DWORD Written;
    BOOL Result = WriteFile(Output, &File, sizeof(File), &Written, NULL) && Written == sizeof(File) &&
                  WriteFile(Output, &Info, sizeof(Info), &Written, NULL) && Written == sizeof(Info);
    while (Result && Remaining)
    {
        DWORD Block = min(Remaining, sizeof(Pixels));
        Result = WriteFile(Output, Pixels, Block, &Written, NULL) && Written == Block;
        Remaining -= Block;
    }
    CloseHandle(Output);
    return Result;
}

static const PROPERTYKEY DocumentTitle = { FMTID_SummaryInformation, PIDSI_TITLE };

static BOOL
WriteTestDocument(
    _In_ PCWSTR Path,
    _In_ PCWSTR Title)
{
    CComPtr<IStorage> File;
    HRESULT hr = StgCreateDocfile(Path, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &File);
    File.Release();
    CComPtr<IShellItem2> Item;
    CComPtr<IPropertyStore> Store;
    if (SUCCEEDED(hr))
        hr = SHCreateItemFromParsingName(Path, NULL, IID_IShellItem2, reinterpret_cast<void **>(&Item));
    if (SUCCEEDED(hr))
        hr = Item->GetPropertyStore(GPS_READWRITE, IID_IPropertyStore, reinterpret_cast<void **>(&Store));
    PROPVARIANT Value = {};
    Value.vt = VT_LPWSTR;
    Value.pwszVal = const_cast<PWSTR>(Title);
    if (SUCCEEDED(hr))
        hr = Store->SetValue(DocumentTitle, Value);
    if (SUCCEEDED(hr))
        hr = Store->Commit();
    if (FAILED(hr))
        LogEvent(L"Create document %s  0x%08lx", Path, hr);
    return SUCCEEDED(hr);
}

static BOOL
CheckDocumentTitle(
    _In_ PCWSTR Path,
    _In_ PCWSTR Expected)
{
    CComPtr<IShellItem2> Item;
    CComHeapPtr<WCHAR> Title;
    HRESULT hr = SHCreateItemFromParsingName(Path, NULL, IID_IShellItem2, reinterpret_cast<void **>(&Item));
    if (SUCCEEDED(hr))
        hr = Item->GetString(DocumentTitle, &Title);
    BOOL Pass = SUCCEEDED(hr) && Title && !lstrcmpW(Title, Expected);
    if (!Pass)
        LogEvent(L"Read document %s  expected %s  got %s  0x%08lx", Path, Expected,
                 Title ? static_cast<PCWSTR>(Title) : L"", hr);
    return Pass;
}

struct ControlSearch
{
    int Id;
    HWND Window;
};

static BOOL
CALLBACK
FindPaneControl(
    _In_ HWND Window,
    _In_ LPARAM Parameter)
{
    ControlSearch *Search = reinterpret_cast<ControlSearch *>(Parameter);
    if (GetDlgCtrlID(Window) != Search->Id)
        return TRUE;
    Search->Window = Window;
    return FALSE;
}

static HWND
FindControl(
    _In_ int Id)
{
    ControlSearch Search = { Id, NULL };
    EnumChildWindows(Browser->FrameWindow(), FindPaneControl, reinterpret_cast<LPARAM>(&Search));
    return Search.Window;
}

static BOOL TestFilePreview()
{
    Command(ID_PREVIEW);
    HWND Pane = FindControl(IDC_FILE_PREVIEW);
    BOOL Pass = FilePreview && Pane && !GetWindow(Pane, GW_CHILD);
    LogEvent(L"File pane with no selection  %s", Pass ? L"PASS" : L"FAIL");
    if (Pass)
        Pass = SUCCEEDED(Browser->Select(1)) && SUCCEEDED(RefreshSelection(TRUE)) && WaitForFrameWork(Browser);

    HWND Edit = Pane ? GetWindow(Pane, GW_CHILD) : NULL;
    WCHAR Text[100] = {};
    if (Pane)
        GetWindowTextW(Edit ? Edit : Pane, Text, _countof(Text));
    Pass = Pass && Edit && (GetWindowLongW(Edit, GWL_STYLE) & ES_READONLY) &&
           !lstrcmpW(Text, Selection.Bytes == 2 ? L"ab" : L"abc");
    LogEvent(L"Text preview  %s  %s", Text, Pass ? L"PASS" : L"FAIL");
    if (Pass)
    {
        MSG Key = {};
        Key.hwnd = Edit;
        Key.message = WM_KEYDOWN;
        Key.wParam = VK_DOWN;
        Pass = !Browser->Translate(&Key);
        Key.wParam = VK_TAB;
        Pass = Pass && Browser->Translate(&Key);
        LogEvent(L"File pane keyboard routing  %s", Pass ? L"PASS" : L"FAIL");
    }
    if (Pass)
    {
        RECT Small = ViewRect, Before, After, Child;
        GetClientRect(Pane, &Before);
        Small.right -= 90;
        Browser->Resize(&Small);
        GetClientRect(Pane, &After);
        GetWindowRect(Edit, &Child);
        Browser->Resize(&ViewRect);
        Pass = After.right < Before.right && After.right == Child.right - Child.left &&
               After.bottom == Child.bottom - Child.top;
        LogEvent(L"File pane resize  %ld x %ld  %s", After.right, After.bottom, Pass ? L"PASS" : L"FAIL");
    }
    if (Pass)
    {
        Pass = SUCCEEDED(Browser->Select(2)) && SUCCEEDED(RefreshSelection(TRUE)) &&
               WaitForFrameWork(Browser) && !GetWindow(Pane, GW_CHILD) && !IsWindow(Edit);
        LogEvent(L"File pane unload on multiple selection  %s", Pass ? L"PASS" : L"FAIL");
    }
    if (Pass)
    {
        for (int i = 0; i < 6 && Pass; ++i)
        {
            Pass = SUCCEEDED(Browser->SelectIndex(i % 2));
            Browser->UpdatePreview();
        }
        Pass = Pass && SUCCEEDED(RefreshSelection(TRUE)) && WaitForFrameWork(Browser);
        Edit = GetWindow(Pane, GW_CHILD);
        Pass = Pass && Edit && GetWindowTextW(Edit, Text, _countof(Text)) &&
               !lstrcmpW(Text, Selection.Bytes == 2 ? L"ab" : L"abc");
        LogEvent(L"File pane latest selection  %s  %s", Text, Pass ? L"PASS" : L"FAIL");
    }
    Browser->UpdatePreview();
    Command(ID_PREVIEW);
    Pass = Pass && WaitForFrameWork(Browser) && !FilePreview && !IsWindow(Pane) &&
           SUCCEEDED(Browser->Select(0)) && SUCCEEDED(RefreshSelection(TRUE));
    LogEvent(L"File pane close during selection  %s", Pass ? L"PASS" : L"FAIL");
    return Pass;
}

static HWND
SelectForEdit(
    _In_ UINT Count)
{
    if (FAILED(Browser->Select(Count)) || FAILED(RefreshSelection(TRUE)) || !WaitForFrameWork(Browser))
        return NULL;

    HWND Edit = FindControl(IDC_PREVIEW_VALUE);
    // The test host runs hidden. Check visibility relative to the frame.
    HWND Dialog = Edit ? GetParent(Edit) : NULL;
    if (!Dialog || !(GetWindowLongW(Dialog, GWL_STYLE) & WS_VISIBLE))
    {
        LogEvent(L"Editor missing for %u selected  window %p", Count, Edit);
        return NULL;
    }
    return Edit;
}

static BOOL TestDocumentEdits()
{
    HWND Edit = SelectForEdit(1);
    if (!Edit)
        return FALSE;

    WCHAR Before[80], After[80];
    GetWindowTextW(Edit, Before, _countof(Before));
    BOOL Pass = (!lstrcmpW(Before, L"Alpha") || !lstrcmpW(Before, L"Bravo"));
    HWND Dialog = GetParent(Edit);
    Pass = Pass && CheckEditorBounds(Dialog);
    SetWindowTextW(Edit, L"Discard");
    Pass = Pass && IsWindowEnabled(GetDlgItem(Dialog, IDOK)) &&
           (GetWindowLongW(GetDlgItem(Dialog, IDOK), GWL_STYLE) & WS_VISIBLE);
    SendDlgItemMessageW(Dialog, IDCANCEL, BM_CLICK, 0, 0);
    GetWindowTextW(Edit, After, _countof(After));
    Pass = Pass && !lstrcmpW(Before, After) && !IsWindowEnabled(GetDlgItem(Dialog, IDOK));
    LogEvent(L"Cancel document edit  %s  %s", Before, Pass ? L"PASS" : L"FAIL");

    SetWindowTextW(Edit, L"Unsaved");
    Browser->UpdatePreview();
    MSG Key = {};
    Key.hwnd = Edit;
    Key.message = WM_KEYDOWN;
    Key.wParam = VK_DELETE;
    Pass = Pass && !Browser->Translate(&Key);
    LogEvent(L"Keep editing keys in the property editor  %s", Pass ? L"PASS" : L"FAIL");
    Key.wParam = VK_ESCAPE;
    Pass = Pass && IsWindow(Edit) && GetWindowTextW(Edit, After, _countof(After)) &&
           !lstrcmpW(After, L"Unsaved") && Browser->Translate(&Key) &&
           GetWindowTextW(Edit, After, _countof(After)) && !lstrcmpW(Before, After);
    LogEvent(L"Keep edit on refresh and cancel with Escape  %s", Pass ? L"PASS" : L"FAIL");
    if (!Pass)
        return FALSE;

    SetWindowTextW(Edit, L"Unsaved");
    Edit = SelectForEdit(2);
    if (!Pass || !Edit)
        return FALSE;
    Dialog = GetParent(Edit);
    WCHAR Label[260], Mixed[80];
    LoadStringW(GetModuleHandleW(NULL), IDS_PREVIEW_MULTIPLE, Mixed, _countof(Mixed));
    GetDlgItemTextW(Dialog, IDC_PREVIEW_PROPERTY, Label, _countof(Label));
    Pass = *Mixed && wcsstr(Label, Mixed) && !GetWindowTextLengthW(Edit) &&
           !IsWindowEnabled(GetDlgItem(Dialog, IDOK)) &&
           CheckDocumentTitle(PreviewFiles[0], L"Alpha") && CheckDocumentTitle(PreviewFiles[1], L"Bravo");
    LogEvent(L"Discard pending edit and show mixed titles  %s", Pass ? L"PASS" : L"FAIL");
    if (!Pass)
        return FALSE;

    SetWindowTextW(Edit, L"Shared title");
    SendDlgItemMessageW(Dialog, IDOK, BM_CLICK, 0, 0);
    Pass = CheckDocumentTitle(PreviewFiles[0], L"Shared title") &&
           CheckDocumentTitle(PreviewFiles[1], L"Shared title");
    Edit = SelectForEdit(2);
    Pass = Pass && Edit && GetWindowTextW(Edit, After, _countof(After)) && !lstrcmpW(After, L"Shared title");
    LogEvent(L"Save and reopen both document titles  %s", Pass ? L"PASS" : L"FAIL");
    if (!Pass)
        return FALSE;

    SetWindowTextW(Edit, L"Final title");
    Key.hwnd = Edit;
    Key.wParam = VK_RETURN;
    Pass = Browser->Translate(&Key) && CheckDocumentTitle(PreviewFiles[0], L"Final title") &&
           CheckDocumentTitle(PreviewFiles[1], L"Final title");
    LogEvent(L"Commit document titles with Enter  %s", Pass ? L"PASS" : L"FAIL");
    if (!Pass || !SetFileAttributesW(PreviewFiles[1], FILE_ATTRIBUTE_READONLY))
        return FALSE;

    Pass = SUCCEEDED(Browser->Select(2)) && SUCCEEDED(RefreshSelection(TRUE)) && WaitForFrameWork(Browser);
    Edit = FindControl(IDC_PREVIEW_VALUE);
    Pass = SetFileAttributesW(PreviewFiles[1], FILE_ATTRIBUTE_NORMAL) && Pass && !Edit;
    LogEvent(L"Read-only document disables selection edits  %s", Pass ? L"PASS" : L"FAIL");
    return Pass && SUCCEEDED(Navigate(TestDir));
}

static BOOL
OpenPreviewFolder(
    _In_ BOOL Photo,
    _In_ BOOL Large = FALSE,
    _In_ BOOL Documents = FALSE)
{
    WCHAR Path[MAX_PATH];
    PCWSTR Name = Photo ? L"Pictures" : L"Documents";
    if (!PathCombineW(Path, TestDir, Name) || !CreateDirectoryW(Path, NULL))
        return FALSE;
    StringCchCopyW(PreviewDir, _countof(PreviewDir), Path);
    if (!PathCombineW(PreviewIni, PreviewDir, L"desktop.ini") ||
        !WritePrivateProfileStringW(L"ViewState", L"FolderType", Name, PreviewIni) ||
        !SetFileAttributesW(PreviewIni, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM) ||
        !SetFileAttributesW(PreviewDir, FILE_ATTRIBUTE_READONLY))
        return FALSE;
    for (UINT i = 0; i < _countof(PreviewFiles); ++i)
    {
        PCWSTR File = Photo ? (i ? L"Bravo.bmp" : L"Alpha.bmp") : PathFindFileNameW(TestFiles[i]);
        if (Documents)
            File = i ? L"Bravo.doc" : L"Alpha.doc";
        if (!PathCombineW(PreviewFiles[i], PreviewDir, File))
            return FALSE;
        SIZE Size = Large ? StressSizes[i] : SIZE{ 2, 1 };
        if (Documents)
        {
            if (!WriteTestDocument(PreviewFiles[i], i ? L"Bravo" : L"Alpha"))
                return FALSE;
        }
        else if (!(Photo ? WriteTestBitmap(PreviewFiles[i], Size) : CopyFileW(TestFiles[i], PreviewFiles[i], TRUE)))
            return FALSE;
    }
    return SUCCEEDED(Navigate(PreviewDir)) && FramePreview &&
           Browser->CheckLayout(Photo ? LAYOUTTYPE_PHOTO : LAYOUTTYPE_DOCUMENTS);
}

static BOOL
TestPreviewSelection(
    _In_ BOOL Photo)
{
    static const int Counts[] = { 1, 2, 0 };
    for (int Count : Counts)
    {
        if (FAILED(Browser->Select(Count)) || FAILED(RefreshSelection()) ||
            Selection.Count != static_cast<DWORD>(Count) || !WaitForFrameWork(Browser) ||
            !CheckPreviewSelection(&Selection, Photo))
            return FALSE;
    }
    int Type = Photo ? LAYOUTTYPE_PHOTO : LAYOUTTYPE_DOCUMENTS;
    return SUCCEEDED(Browser->SetExternalPane(true)) && Browser->CheckLayout(Type) &&
           SUCCEEDED(Browser->SetExternalPane(false)) && Browser->CheckLayout(Type) &&
           SUCCEEDED(Navigate(TestDir)) && !FramePreview && Browser->CheckLayout(LAYOUTTYPE_NORMAL);
}

static void FinishTest()
{
    ClearPreviewFolder();
    for (auto &File : TestFiles)
    {
        if (*File)
            DeleteFileW(File);
    }
    if (*TestDir)
        RemoveDirectoryW(TestDir);
    if (*TestXml)
        DeleteFileW(TestXml);
    if (TestLog != INVALID_HANDLE_VALUE)
        CloseHandle(TestLog);
}

static BOOL
TestFolderLayout(
    _In_ PCWSTR Name,
    _In_ int Expected)
{
    WCHAR Directory[MAX_PATH], Ini[MAX_PATH];
    if (!PathCombineW(Directory, TestDir, Name) || !PathCombineW(Ini, Directory, L"desktop.ini") ||
        !CreateDirectoryW(Directory, NULL))
        return FALSE;

    BOOL Pass = WritePrivateProfileStringW(L"ViewState", L"FolderType", Name, Ini) &&
                SetFileAttributesW(Ini, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM) &&
                SetFileAttributesW(Directory, FILE_ATTRIBUTE_READONLY) &&
                SUCCEEDED(Browser->Open(Directory)) && Browser->CheckLayout(Expected);
    if (Pass && Expected == LAYOUTTYPE_PHOTO)
    {
        Pass = WriteTestXml(TestLayout) && SUCCEEDED(Browser->LoadLayout(TestXml)) &&
               Browser->CheckLayout(Expected) && SUCCEEDED(Browser->LoadLayout(NULL)) &&
               Browser->CheckLayout(Expected);
    }
    BOOL Restored = SUCCEEDED(Browser->Open(TestDir)) && Browser->CheckLayout(LAYOUTTYPE_NORMAL);
    SetFileAttributesW(Directory, FILE_ATTRIBUTE_NORMAL);
    DeleteFileW(Ini);
    return RemoveDirectoryW(Directory) && Restored && Pass;
}

static void TestStep()
{
    static int Step, Attempts;
    static UINT BeforeSave, Round;
    static const int Counts[] = { 0, 1, 2, 0 };
    TestStage("frame test", Step, Attempts);
    int Items = Browser->Count();
    if (Items != 2 && ++Attempts < 100)
        return;
    BOOL Pass = Items == 2;
    if (!Pass)
        LogEvent(L"Step %d timed out waiting for two items  found %d", Step, Items);
    if (Pass && Step == 0)
    {
        Pass = Browser->CheckFrame() && TestFrameTasks(Browser);
        if (!*XmlFile)
            Pass = Pass && WriteTestXml(TestLayout);
        Pass = Pass && SUCCEEDED(Browser->LoadLayout(*XmlFile ? XmlFile : TestXml)) && Browser->CheckInset();
        LogEvent(L"Host layout moves the view  %s", Pass ? L"PASS" : L"FAIL");
        Pass = Pass && WriteTestXml("<duixml><element resid=\"FolderLayout\"/></duixml>") &&
               FAILED(Browser->LoadLayout(TestXml)) && Browser->CheckInset() &&
               SUCCEEDED(Browser->RefreshViewFrame()) && Browser->CheckInset() &&
               SUCCEEDED(Browser->LoadLayout(NULL));
        LogEvent(L"Keep layout after missing view host  %s", Pass ? L"PASS" : L"FAIL");
        Pass = Pass && TestPreviewInitializers(TestFiles[0]) && TestFilePreview();
    }
    if (Pass && Step < (int)_countof(Counts))
    {
        int Count = Counts[Step];
        HRESULT hr = Browser->Select(Count);
        if (SUCCEEDED(hr))
            hr = RefreshSelection();
        Pass = SUCCEEDED(hr) && Selection.Count == (DWORD)Count && CheckPane(&Selection);
        if (Count == 1)
            Pass = Pass && (Selection.Bytes == 2 || Selection.Bytes == 3);
        else if (Count == 2)
            Pass = Pass && Selection.Bytes == 5;
        else
            Pass = Pass && !Selection.Bytes;
        LogEvent(L"Selection %d  bytes %lu  result 0x%08lX  %s", Count,
                 (DWORD)Selection.Bytes, hr, Pass ? L"PASS" : L"FAIL");
        if (Pass)
        {
            ++Step;
            return;
        }
    }
    else if (Pass && Step == 4)
    {
        HRESULT hr = LoadPane(Frame, Tree, NULL, L"MissingPane");
        Pass = FAILED(hr) && CheckPane(&Selection);
        LogEvent(L"Keep pane after invalid resource  %s", Pass ? L"PASS" : L"FAIL");
        if (Pass && WriteTestXml("<duixml><HWNDElement resid=\"Test\"><element/></duixml>"))
        {
            Resource = L"Test";
            StringCchCopyW(XmlFile, _countof(XmlFile), TestXml);
            BeforeSave = LoadCount;
            Attempts = 0;
            ++Step;
            return;
        }
        Pass = FALSE;
    }
    else if (Pass && Step == 7)
    {
        Pass = Browser->CheckFrame() && SUCCEEDED(RefreshSelection()) && !Selection.Count;
        LogEvent(L"Replace the shell view  %s", Pass ? L"PASS" : L"FAIL");
        Pass = Pass && TestFolderLayout(L"Pictures", LAYOUTTYPE_PHOTO) &&
               TestFolderLayout(L"Videos", LAYOUTTYPE_PHOTO) &&
               TestFolderLayout(L"MusicAlbum", LAYOUTTYPE_MUSIC) &&
               TestFolderLayout(L"Documents", LAYOUTTYPE_DOCUMENTS) &&
               TestFolderLayout(L"Downloads", LAYOUTTYPE_DOCUMENTS) &&
               TestFolderLayout(L"UnknownFolderType", LAYOUTTYPE_NORMAL) && OpenPreviewFolder(FALSE);
        if (Pass)
        {
            ++Step;
            Attempts = 0;
            return;
        }
    }
    else if (Pass && (Step == 8 || Step == 9))
    {
        static BOOL Editing;
        Pass = Editing ? TestDocumentEdits() : TestPreviewSelection(Step == 9);
        ClearPreviewFolder();
        if (Pass && Step == 8 && !Editing)
        {
            if (OpenPreviewFolder(FALSE, FALSE, TRUE))
            {
                Editing = TRUE;
                Attempts = 0;
                return;
            }
            Pass = FALSE;
        }
        Editing = FALSE;
        if (Pass && (Step == 8 || Stress))
        {
            Pass = OpenPreviewFolder(TRUE, Step == 9);
            if (Pass)
            {
                ++Step;
                Attempts = 0;
                return;
            }
        }
    }
    else if (Pass && (Step == 10 || Step == 11))
    {
        const UINT Rounds = 3;
        if (Step == 10)
        {
            if (!Round)
                Pass = TestLargePreviews(Browser);
            ++Round;
            Pass = Pass && TestPreviewNavigation(Browser, TestDir, Round);
            TestStage("return to pictures", Round);
            Pass = Pass && SUCCEEDED(Navigate(PreviewDir));
            Step = 11;
        }
        else
        {
            Pass = TestFrameShutdown(Browser, Round);
            TestStage("recreate frame", Round);
            Pass = Pass && SUCCEEDED(Browser->Initialize(Frame, &ViewRect, Registered)) &&
                   SUCCEEDED(Navigate(Round < Rounds ? PreviewDir : TestDir)) && SUCCEEDED(ReloadXml());
            Step = 10;
        }

        if (Pass && (Step == 11 || Round < Rounds))
        {
            if (FramePreview && Browser->CheckLayout(LAYOUTTYPE_PHOTO))
            {
                Attempts = 0;
                return;
            }
            Pass = FALSE;
        }
        Pass = Pass && !FramePreview && Browser->CheckLayout(LAYOUTTYPE_NORMAL) && WaitForFrameWork(Browser);
        LogEvent(L"Repeated preview navigation and shutdown  %s", Pass ? L"PASS" : L"FAIL");
        ClearPreviewFolder();
    }
    else if (Pass)
    {
        if (LoadCount == BeforeSave && ++Attempts < 40)
            return;
        Pass = LoadCount != BeforeSave && CheckPane(&Selection);
        if (Step == 5)
        {
            Pass = Pass && FAILED(LoadResult);
            LogEvent(L"Keep pane after malformed XML  %s", Pass ? L"PASS" : L"FAIL");
            if (Pass && WriteTestXml("<duixml><HWNDElement layout=\"BorderLayout()\" resid=\"Test\">"
                                     "<element id=\"Atom(Title)\" layoutpos=\"top\" height=\"32rp\"/>"
                                     "<element id=\"Atom(Selection)\" layoutpos=\"client\"/>"
                                     "<TouchButton/><TouchEdit2/><TouchScrollViewer/>"
                                     "</HWNDElement></duixml>"))
            {
                BeforeSave = LoadCount;
                Attempts = 0;
                ++Step;
                return;
            }
            Pass = FALSE;
        }
        else
        {
            Pass = Pass && SUCCEEDED(LoadResult) && TreeView_GetCount(Tree) == 6;
            LogEvent(L"Reload after corrected save  %s", Pass ? L"PASS" : L"FAIL");
            Command(ID_RESET);
            Pass = Pass && SUCCEEDED(LoadResult) && CheckPane(&Selection);
            LogEvent(L"Embedded pane  %s", Pass ? L"PASS" : L"FAIL");
            if (Pass && SUCCEEDED(Navigate(TestDir)))
            {
                Attempts = 0;
                ++Step;
                return;
            }
            Pass = FALSE;
        }
    }
    KillTimer(Frame, ID_TEST);
    if (Pass)
        Pass = TestFrameShutdown(Browser);
    LogEvent(Pass ? L"PASS" : L"FAIL");
    DestroyWindow(Frame);
    PostQuitMessage(Pass ? 0 : 1);
}

static LRESULT
CALLBACK
WindowProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    switch (Message)
    {
        case WM_CREATE:
            Frame = Window;
            CreateControls();
            return 0;
        case WM_GETMINMAXINFO:
        {
            MINMAXINFO *Info = reinterpret_cast<MINMAXINFO *>(LParam);
            Info->ptMinTrackSize.x = Pixels(740);
            Info->ptMinTrackSize.y = Pixels(510);
            return 0;
        }
        case WM_SIZE:
            if (WParam != SIZE_MINIMIZED && Tree)
                Layout(LOWORD(LParam), HIWORD(LParam));
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(LParam) == HTCLIENT && (HWND)WParam == Window)
            {
                POINT Point;
                GetCursorPos(&Point);
                ScreenToClient(Window, &Point);
                if (PtInRect(&Divider, Point))
                {
                    SetCursor(LoadCursorW(NULL, IDC_SIZENS));
                    return TRUE;
                }
            }
            break;
        case WM_LBUTTONDOWN:
        {
            POINT Point = { (SHORT)LOWORD(LParam), (SHORT)HIWORD(LParam) };
            if (PtInRect(&Divider, Point))
                SetCapture(Window);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (GetCapture() == Window && (WParam & MK_LBUTTON))
            {
                RECT Client;
                GetClientRect(Window, &Client);
                int Height = Client.bottom - Pixels(31) - (SHORT)HIWORD(LParam);
                PaneHeight = max(Pixels(48), min(Height, Client.bottom - Pixels(190)));
                Layout(Client.right, Client.bottom);
            }
            break;
        case WM_LBUTTONUP:
            if (GetCapture() == Window)
                ReleaseCapture();
            break;
        case WM_COMMAND:
            if (HIWORD(WParam) == BN_CLICKED)
                Command(LOWORD(WParam));
            return 0;
        case WM_NOTIFY:
        {
            NMHDR *Header = reinterpret_cast<NMHDR *>(LParam);
            if (Header->hwndFrom == Tree && Header->code == TVN_SELCHANGEDW)
                InspectElement(Properties);
            break;
        }
        case WM_INSPECT_ELEMENT:
            InspectElement(Properties);
            return 0;
        case WM_UPDATE_SELECTION:
            SetTimer(Window, WM_UPDATE_SELECTION, 45, NULL);
            return 0;
        case WM_OPEN_FOLDER:
        {
            WCHAR Path[MAX_PATH];
            if (Browser->SelectedFolder(Path) == S_OK)
                Navigate(Path);
            return 0;
        }
        case WM_TIMER:
            if (InTestStep)
                return 0;
            if (WParam == ID_TEST)
            {
                // Shell navigation can run a nested message loop.
                InTestStep = TRUE;
                TestStep();
                InTestStep = FALSE;
            }
            else if (WParam == WM_UPDATE_SELECTION)
            {
                KillTimer(Window, WM_UPDATE_SELECTION);
                RefreshSelection();
            }
            else if (WParam == ID_WATCH)
            {
                if (LastCount != Browser->Count())
                    RefreshSelection();
                if (*XmlFile && XmlChanged(XmlFile, &Watched))
                    ReloadXml();
                if (*LayoutFile && XmlChanged(LayoutFile, &LayoutWatched))
                    ReloadLayout();
            }
            return 0;
        case WM_DESTROY:
            ClosePane();
            Browser->Close();
            if (!Testing)
                PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(Window, Message, WParam, LParam);
}

static int RunFrame()
{
    RECT Bounds = {0, 0, Pixels(1060), Pixels(690)};
    RECT Work = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &Work, 0);
    WNDCLASSW Class = {};
    Class.lpfnWndProc = WindowProc;
    Class.hInstance = GetModuleHandleW(NULL);
    Class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    Class.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    Class.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    Class.lpszClassName = L"ReactOSDUIFrame";
    if (!RegisterClassW(&Class))
        return 1;

    int Width = min(Bounds.right, Work.right - Work.left);
    int Height = min(Bounds.bottom, Work.bottom - Work.top);
    int X = Work.left + (Work.right - Work.left - Width) / 2;
    int Y = Work.top + (Work.bottom - Work.top - Height) / 2;
    HWND Window = CreateWindowW(Class.lpszClassName, L"DirectUI Pane Inspector",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, X, Y,
                                Width, Height, NULL, NULL, Class.hInstance, NULL);
    if (!Window)
        return 1;

    GetClientRect(Window, &Bounds);
    Layout(Bounds.right, Bounds.bottom);
    HRESULT FolderResult = Browser->Initialize(Frame, &ViewRect, Registered);
    if (FAILED(FolderResult))
    {
        if (!Testing)
            MessageBoxW(Frame, L"Could not create the shell view frame.", L"DirectUI Pane Inspector", MB_ICONERROR);
        DestroyWindow(Window);
        return 1;
    }
    FolderResult = Navigate(FolderPath);
    HRESULT hr = ReloadXml();
    if (FilePreview && !Testing)
    {
        FilePreview = FALSE;
        Command(ID_PREVIEW);
    }
    if (*LayoutFile && !Testing)
        ReloadLayout();
    if (FAILED(FolderResult) && SUCCEEDED(hr))
    {
        Report(L"Open folder", FolderResult);
        if (Testing)
            hr = FolderResult;
    }
    if (FAILED(hr) && *XmlFile && !Testing && SUCCEEDED(LoadPane(Frame, Tree, NULL, L"DetailsPane")))
        ShowDetails(&Selection);
    if (Testing && FAILED(hr))
    {
        LogEvent(L"FAIL");
        DestroyWindow(Window);
        return 1;
    }
    SetTimer(Window, ID_WATCH, 500, NULL);
    if (Testing)
        SetTimer(Window, ID_TEST, 160, NULL);
    else
        ShowWindow(Window, SW_SHOWNORMAL);
    MSG Msg;
    while (GetMessageW(&Msg, NULL, 0, 0) > 0)
    {
        if (Msg.message == WM_SYSKEYDOWN && Msg.wParam == 'P' && GetKeyState(VK_MENU) < 0)
        {
            Command(ID_PREVIEW);
            continue;
        }
        if (Msg.message == WM_KEYDOWN)
        {
            if (Msg.wParam == VK_F5)
            {
                Command(ID_RELOAD);
                continue;
            }
            if (Msg.wParam == VK_RETURN && Msg.hwnd == Address)
            {
                Command(ID_GO);
                continue;
            }
            if (Msg.wParam == 'O' && GetKeyState(VK_CONTROL) < 0)
            {
                Command(ID_OPEN);
                continue;
            }
        }
        if (Msg.message >= WM_KEYFIRST && Msg.message <= WM_KEYLAST && Browser->Translate(&Msg))
            continue;
        if (IsDialogMessageW(Window, &Msg))
            continue;
        TranslateMessage(&Msg);
        DispatchMessageW(&Msg);
    }
    return (int)Msg.wParam;
}

int
WINAPI
wWinMain(
    _In_ HINSTANCE Instance,
    _In_opt_ HINSTANCE Previous,
    _In_ PWSTR CommandLine,
    _In_ int Show)
{
    int Count;
    PWSTR *Args = CommandLineToArgvW(GetCommandLineW(), &Count);
    if (!Args)
        return 1;
    GetModuleFileNameW(NULL, XmlFile, _countof(XmlFile));
    PathRemoveFileSpecW(XmlFile);
    StringCchCopyW(FolderPath, _countof(FolderPath), XmlFile);
    if (!PathAppendW(XmlFile, L"duiframe.xml") || !PathFileExistsW(XmlFile))
        XmlFile[0] = 0;
    for (int i = 1; i < Count; ++i)
    {
        if (!lstrcmpiW(Args[i], L"/test"))
            Testing = TRUE;
        else if (!lstrcmpiW(Args[i], L"/stress"))
            Testing = Stress = TRUE;
        else if (!lstrcmpiW(Args[i], L"/preview"))
            FilePreview = TRUE;
        else if (!lstrcmpiW(Args[i], L"/registered"))
            Registered = TRUE;
        else if (!lstrcmpiW(Args[i], L"/root") && i + 1 < Count)
        {
            ExplicitPane = TRUE;
            Resource = Args[++i];
        }
        else if (!lstrcmpiW(Args[i], L"/layout") && i + 1 < Count)
            StringCchCopyW(LayoutFile, _countof(LayoutFile), Args[++i]);
        else if (!lstrcmpiW(Args[i], L"/folder") && i + 1 < Count)
            StringCchCopyW(FolderPath, _countof(FolderPath), Args[++i]);
        else if (!lstrcmpiW(Args[i], L"/xml") && i + 1 < Count)
        {
            ExplicitPane = TRUE;
            StringCchCopyW(XmlFile, _countof(XmlFile), Args[++i]);
        }
        else
        {
            MessageBoxW(NULL, L"duiframe [/folder path] [/xml file] [/root resid] [/layout file] [/preview] [/registered] [/test] [/stress]",
                        L"DirectUI Pane Inspector", MB_OK);
            LocalFree(Args);
            return 1;
        }
    }

    SetProcessDPIAware();
    HDC Screen = GetDC(NULL);
    if (Screen)
    {
        Scale = GetDeviceCaps(Screen, LOGPIXELSY);
        ReleaseDC(NULL, Screen);
    }
    int Result = 1;
    INITCOMMONCONTROLSEX Init = { sizeof(Init), ICC_WIN95_CLASSES };
    if (InitCommonControlsEx(&Init) && SUCCEEDED(OleInitialize(NULL)))
    {
        // A canceled worker may release its last ATL object after the window closes.
        static CComModule Module;
        Browser = new CComObjectNoLock<CBrowser>();
        Browser->AddRef();
        if (!Testing || StartTest())
        {
            if (!Stress || StartFrameMonitor(TestLog))
                Result = RunFrame();
            else
                LogEvent(L"Could not start the frame monitor  %lu  FAIL", GetLastError());
            if (Stress)
                StopFrameMonitor();
        }
        Browser->Release();
        if (Font)
            DeleteObject(Font);
        if (Testing)
            FinishTest();
        OleUninitialize();
    }
    LocalFree(Args);
    return Result;
}

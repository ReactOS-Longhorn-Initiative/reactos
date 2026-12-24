/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Standalone shell view and DirectUI pane test window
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
    ID_WATCH,
    ID_TEST
};

static HWND Frame, Address, Tree, Properties, Events, Status, XmlName;
static HWND Up, Go, None, One, Two, OpenXml, Reload, Reset, TreeTitle, PropTitle, EventsTitle;
static HFONT Font;
static CBrowser *Browser;
static RECT ViewRect, Divider;
static int PaneHeight;
static WCHAR FolderPath[MAX_PATH], XmlFile[MAX_PATH];
static PCWSTR Resource = L"DetailsPane";
static WIN32_FILE_ATTRIBUTE_DATA Watched;
static UINT LoadCount;
static HRESULT LoadResult;
static DETAILS Selection;
static BOOL Testing;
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
    if (Events)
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
    int PaneTop = max(Body + Pixels(76), Bottom - Requested);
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
    MoveWindow(XmlName, Pad + Pixels(284), Top, Right - Pad - Pixels(284), Row, TRUE);

    SetRect(&ViewRect, Pad, Body, LeftEnd, PaneTop - Gap);
    Browser->Resize(&ViewRect);
    SetRect(&Divider, Pad, ViewRect.bottom, LeftEnd, PaneTop);
    RECT Pane = { Pad, PaneTop, LeftEnd, Bottom };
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

static HRESULT RefreshSelection()
{
    DETAILS Data;
    HRESULT hr = Browser->ReadSelection(&Data);
    if (Data.Count > 1)
        StringCchCopyW(Data.Location, _countof(Data.Location), FolderPath);
    LastCount = Browser->Count();
    EnableWindow(One, LastCount > 0);
    EnableWindow(Two, LastCount > 1);
    if (memcmp(&Data, &Selection, sizeof(Data)))
    {
        Selection = Data;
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
                 HRESULT_FROM_WIN32(ERROR_DIRECTORY) : Browser->Open(Frame, Full, &ViewRect);
    if (FAILED(hr))
    {
        Report(L"Open folder", hr);
        return hr;
    }
    StringCchCopyW(FolderPath, _countof(FolderPath), Full);
    SetWindowTextW(Address, FolderPath);
    EnableWindow(Up, !PathIsRootW(FolderPath));
    Report(FolderPath, S_OK);
    RefreshSelection();
    return S_OK;
}

static BOOL XmlChanged()
{
    WIN32_FILE_ATTRIBUTE_DATA Data = {};
    GetFileAttributesExW(XmlFile, GetFileExInfoStandard, &Data);
    return CompareFileTime(&Watched.ftLastWriteTime, &Data.ftLastWriteTime) ||
           Watched.nFileSizeLow != Data.nFileSizeLow || Watched.nFileSizeHigh != Data.nFileSizeHigh;
}

static HRESULT ReloadXml()
{
    ++LoadCount;
    ZeroMemory(&Watched, sizeof(Watched));
    if (*XmlFile)
        GetFileAttributesExW(XmlFile, GetFileExInfoStandard, &Watched);
    SetWindowTextW(XmlName, *XmlFile ? XmlFile : L"Embedded Details Pane");
    HRESULT hr = LoadPane(Frame, Tree, *XmlFile ? XmlFile : NULL, Resource);
    LoadResult = hr;
    if (SUCCEEDED(hr))
    {
        ShowDetails(&Selection);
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
                StringCchCopyW(XmlFile, _countof(XmlFile), Path);
                ReloadXml();
            }
            break;
        }
        case ID_RESET:
            XmlFile[0] = 0;
            Resource = L"DetailsPane";
            ReloadXml();
            break;
        case ID_RELOAD:
            ReloadXml();
            break;
    }
}

static WCHAR TestDir[MAX_PATH], TestFiles[2][MAX_PATH], TestXml[MAX_PATH];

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

static void FinishTest()
{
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

static void TestStep()
{
    static int Step, Attempts;
    static UINT BeforeSave;
    static const int Counts[] = { 0, 1, 2, 0 };
    if (Browser->Count() != 2 && ++Attempts < 100)
        return;
    BOOL Pass = Browser->Count() == 2;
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
        }
    }
    LogEvent(Pass ? L"PASS" : L"FAIL");
    KillTimer(Frame, ID_TEST);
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
            if (WParam == ID_TEST)
                TestStep();
            else if (WParam == WM_UPDATE_SELECTION)
            {
                KillTimer(Window, WM_UPDATE_SELECTION);
                RefreshSelection();
            }
            else if (WParam == ID_WATCH)
            {
                if (LastCount != Browser->Count())
                    RefreshSelection();
                if (*XmlFile && XmlChanged())
                    ReloadXml();
            }
            return 0;
        case WM_DESTROY:
            Browser->Close();
            ClosePane();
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
    HRESULT FolderResult = Navigate(FolderPath);
    HRESULT hr = ReloadXml();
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
        if (Msg.message == WM_KEYDOWN)
        {
            if (Msg.wParam == VK_F5)
            {
                ReloadXml();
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
        else if (!lstrcmpiW(Args[i], L"/root") && i + 1 < Count)
            Resource = Args[++i];
        else if (!lstrcmpiW(Args[i], L"/folder") && i + 1 < Count)
            StringCchCopyW(FolderPath, _countof(FolderPath), Args[++i]);
        else if (!lstrcmpiW(Args[i], L"/xml") && i + 1 < Count)
            StringCchCopyW(XmlFile, _countof(XmlFile), Args[++i]);
        else
        {
            MessageBoxW(NULL, L"duiframe [/folder path] [/xml file] [/root resid] [/test]",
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
        if (SUCCEEDED(StartDirectUI()))
        {
            Browser = new CComObjectNoLock<CBrowser>();
            Browser->AddRef();
            if (!Testing || StartTest())
                Result = RunFrame();
            Browser->Release();
            if (Font)
                DeleteObject(Font);
            if (Testing)
                FinishTest();
            StopDirectUI();
        }
        OleUninitialize();
    }
    LocalFree(Args);
    return Result;
}

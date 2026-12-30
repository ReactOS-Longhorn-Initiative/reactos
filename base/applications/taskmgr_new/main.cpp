/*
 * PROJECT:     ReactOS Task Manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Main window and pages
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "controls.h"
#include "kevents.h"
#include "resource.h"

#include <shellapi.h>
#include <winsvc.h>
#include <deque>
#include <set>
#include <stdarg.h>
#include <stdio.h>

using namespace DirectUI;

#define WINDOW_CLASS        L"TaskManagerNewWindow"
#define WM_KERNEL_EVENTS    (WM_APP + 1)
#define NORMAL_WIDTH        900
#define NORMAL_HEIGHT       580

#define TIMER_SAMPLE        1
#define TIMER_PROCESSES     2
#define PROCESS_DELAY       200
#define SPEED_HIGH          500
#define SPEED_NORMAL        1000
#define SPEED_LOW           4000
#define SERVICE_INTERVAL    5       /* Samples between updates of the services */
#define NEW_IMAGES_PER_TICK 8       /* Reading icons is slow, so do a few at a time */
#define MAX_EVENTS          2000
#define RUN_DIALOG_ORDINAL  61
#define RUN_CALC_DIRECTORY  4
#define DISK_TILE_COUNT     8
#define TILE_COUNT          (DiskTile + DISK_TILE_COUNT)
#define STAT_COUNT          6
#define INFO_COUNT          5
#define FILTER_COUNT        3

#define KB 1024.0
#define MB (1024.0 * 1024.0)
#define GB (1024.0 * 1024.0 * 1024.0)

typedef enum _PAGE
{
    ProcessesPage,
    PerformancePage,
    HistoryPage,
    EventsPage,
    DetailsPage,
    ServicesPage,
    PageCount
} PAGE;

typedef enum _TILE
{
    CpuTile,
    MemoryTile,
    ProcessorsTile,
    DiskTile    /* The first one, the number of the disk is added to it */
} TILE;

typedef enum _CPU_VIEW
{
    OverallView,
    LogicalView,
    NodeView
} CPU_VIEW;

typedef struct _IMAGE_INFO
{
    std::wstring Description;
    HICON Icon;
} IMAGE_INFO, *PIMAGE_INFO;

/* What one program did since the Task Manager started */
typedef struct _APP_RECORD
{
    std::wstring Name;
    ULONG Running;
    ULONG Launches;
    ULONG Exits;
    ULONG Threads;
    ULONG Images;
    ULONG LastExit;
    ULONG64 CpuTime;
    ULONG_PTR ThreadCpus;
} APP_RECORD, *PAPP_RECORD;

typedef struct _LOG_ENTRY
{
    ULONG64 Number;
    KERNEL_EVENT Event;
    std::wstring ProcessName;
    std::wstring ParentName;
} LOG_ENTRY, *PLOG_ENTRY;

typedef struct _SERVICE_ENTRY
{
    std::wstring Name;
    std::wstring DisplayName;
    ULONG ProcessId;
    ULONG State;
} SERVICE_ENTRY, *PSERVICE_ENTRY;

typedef struct _WINDOW_SEARCH
{
    std::map<ULONG, HWND> Windows;
} WINDOW_SEARCH, *PWINDOW_SEARCH;

typedef VOID (WINAPI *PRUN_DIALOG)(HWND, HICON, LPCWSTR, LPCWSTR, LPCWSTR, UINT);

/* TEXT ***********************************************************************/

static
std::wstring
GetText(
    _In_ UINT Id)
{
    WCHAR Text[256] = L"";

    LoadStringW(GetModuleHandleW(NULL), Id, Text, _countof(Text));
    return Text;
}

static
std::wstring
FormatV(
    _In_ PCWSTR Format,
    _In_ va_list Arguments)
{
    WCHAR Text[1024];

    _vsnwprintf(Text, _countof(Text) - 1, Format, Arguments);
    Text[_countof(Text) - 1] = UNICODE_NULL;
    return Text;
}

static
std::wstring
Print(
    _In_ PCWSTR Format,
    ...)
{
    std::wstring Text;
    va_list Arguments;

    va_start(Arguments, Format);
    Text = FormatV(Format, Arguments);
    va_end(Arguments);
    return Text;
}

static
std::wstring
PrintId(
    _In_ UINT Id,
    ...)
{
    std::wstring Format = GetText(Id), Text;
    va_list Arguments;

    va_start(Arguments, Id);
    Text = FormatV(Format.c_str(), Arguments);
    va_end(Arguments);
    return Text;
}

static
std::wstring
FormatSize(
    _In_ double Bytes)
{
    if (Bytes >= GB)
        return Print(L"%.1f GB", Bytes / GB);
    if (Bytes >= MB)
        return Print(L"%.1f MB", Bytes / MB);
    return Print(L"%.0f KB", Bytes / KB);
}

static
std::wstring
FormatRate(
    _In_ double Bytes)
{
    return FormatSize(Bytes) + L"/s";
}

static
std::wstring
FormatDuration(
    _In_ ULONG64 Seconds,
    _In_ BOOL HasDays)
{
    ULONG Days = (ULONG)(Seconds / 86400), Hours = (ULONG)(Seconds / 3600);
    ULONG Minutes = (ULONG)(Seconds / 60 % 60), Rest = (ULONG)(Seconds % 60);

    if (HasDays)
        return Print(L"%lu:%02lu:%02lu:%02lu", Days, Hours % 24, Minutes, Rest);
    return Print(L"%lu:%02lu:%02lu", Hours, Minutes, Rest);
}

/** Writes a processor mask as ranges, like 0-3,6. */
static
std::wstring
FormatMask(
    _In_ ULONG_PTR Mask)
{
    const int Bits = sizeof(Mask) * 8;
    std::wstring Text;

    for (int First = 0; First < Bits; First++)
    {
        int Last = First;

        if (!(Mask >> First & 1))
            continue;
        while (Last + 1 < Bits && (Mask >> (Last + 1) & 1))
            Last++;

        if (!Text.empty())
            Text += L",";
        Text += (First == Last) ? Print(L"%d", First) : Print(L"%d-%d", First, Last);
        First = Last;
    }
    return Text;
}

static
std::wstring
LowerCase(
    _In_ std::wstring Text)
{
    if (!Text.empty())
        CharLowerBuffW(&Text[0], (DWORD)Text.size());
    return Text;
}

static
LIST_CELL
TextCell(
    _In_ const std::wstring& Text)
{
    LIST_CELL Cell = { Text, 0, NO_HEAT };

    return Cell;
}

static
LIST_CELL
NumberCell(
    _In_ const std::wstring& Text,
    _In_ double Value,
    _In_ double Heat = NO_HEAT)
{
    LIST_CELL Cell = { Text, Value, Heat };

    return Cell;
}

static
LIST_CELL
CountCell(
    _In_ ULONG Value)
{
    return NumberCell(Print(L"%lu", Value), Value);
}

static
LIST_CELL
PercentCell(
    _In_ double Value)
{
    return NumberCell(Print(L"%.1f%%", Value), Value, Value / 100);
}

/** Identifies a process even when its id is used again. */
static
ULONG64
ProcessKey(
    _In_ const PROCESS_STATE& Process)
{
    ULONG Creation = (ULONG)(Process.CreateTime >> 10);

    return (ULONG64)Creation << 32 | Process.ProcessId;
}

/* APPLICATION ****************************************************************/

class TaskApp : public ITaskListOwner
{
public:
    TaskApp();

    HRESULT Start(_In_ HINSTANCE Instance, _In_ int ShowCommand);
    void Finish();
    HRESULT OnMessage(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam);
    void OnClick(_In_ Element* Target);
    void OnRightClick(_In_ Element* Target);

    virtual void OnListSelect(_In_ TaskList* List);
    virtual void OnListMenu(_In_ TaskList* List, _In_ POINT Point);
    virtual void OnListDelete(_In_ TaskList* List);

private:
    Element* Find(_In_ PCWSTR Name);
    void SetText(_In_ PCWSTR Name, _In_ const std::wstring& Text);
    void Show(_In_ PCWSTR Name, _In_ bool IsVisible);
    HRESULT FindElements();
    void AddColumns();

    void ShowPage(_In_ int Page);
    void ShowTile(_In_ int Tile);
    void ResizeWindow(_In_ int Width, _In_ int Height);
    void SetCompact(_In_ BOOL IsCompact);
    void SetSpeed(_In_ UINT Command);
    void CheckGraphItems();
    void UpdateCommands();

    void Sample();
    void Refresh();
    void TakeEvents();
    void Record(_In_ const KERNEL_EVENT& Event);
    void RecordChanges();
    PAPP_RECORD GetApp(_In_ const std::wstring& Name);
    std::wstring GetProcessName(_In_ ULONG ProcessId);
    const IMAGE_INFO* GetImage(_In_ const std::wstring& Path);

    void RefreshProcesses(_In_ TaskList* List, _In_ BOOL IsCompact);
    void RefreshPerformance();
    void RefreshCpuList();
    void RefreshHistory();
    void RefreshEvents();
    void RefreshDetails();
    void RefreshServices();
    void SetStat(_In_ int Index, _In_ UINT LabelId, _In_ const std::wstring& Text);
    void SetInfo(_In_ int Index, _In_ UINT LabelId, _In_ const std::wstring& Text);

    TaskList* GetActiveList();
    PPROCESS_STATE GetSelectedProcess();
    HANDLE OpenChecked(_In_ const PROCESS_STATE& Process, _In_ DWORD Access);
    void Fail(_In_ DWORD Error);
    void EndTask(_In_ BOOL IsForced);
    void SetPriority(_In_ UINT Command);
    void OpenAffinity();
    void CloseAffinity(_In_ BOOL IsApplied);
    void OpenLocation();
    void ControlSelectedService(_In_ BOOL IsStart);
    void RunTask();
    void OnCommand(_In_ UINT Command);
    UINT TrackMenu(_In_ int Index, _In_ POINT Point);

    HINSTANCE m_Instance;
    HWND m_Window;
    HMENU m_Menu;
    HMENU m_Popups;
    NativeHWNDHost* m_Host;
    HWNDElement* m_Root;
    DUIXmlParser* m_Parser;
    TaskList* m_ProcessList;
    TaskList* m_CompactList;
    TaskList* m_CpuList;
    TaskList* m_HistoryList;
    TaskList* m_EventList;
    TaskList* m_DetailsList;
    TaskList* m_ServiceList;
    TaskGraph* m_Graph;
    ProcessorPicker* m_Picker;
    TaskTile* m_Tiles[TILE_COUNT];

    SystemSampler m_Sampler;
    KernelEvents m_Events;
    std::vector<History> m_NodeLoad;
    std::vector<History> m_NodeKernel;
    std::map<ULONG, HWND> m_Windows;
    std::map<ULONG, std::wstring> m_Names;
    std::map<std::wstring, IMAGE_INFO> m_Images;
    std::map<std::wstring, APP_RECORD> m_Apps;
    std::map<ULONG64, ULONG64> m_Closing;
    std::deque<LOG_ENTRY> m_Log;
    std::vector<SERVICE_ENTRY> m_Services;
    ULONG64 m_NextEvent;
    BOOL m_Filters[FILTER_COUNT];
    BOOL m_IsLogPaused;
    BOOL m_IsLogChanged;
    BOOL m_IsUpdateWaiting;
    BOOL m_IsCompact;
    int m_TabStripPos;
    int m_TilePos;
    BOOL m_IsOnTop;
    BOOL m_ShowKernel;
    CPU_VIEW m_CpuView;
    int m_Page;
    int m_Tile;
    int m_ServiceAge;
    int m_ImageBudget;
    UINT m_Speed;
    UINT m_SpeedCommand;
    PROCESS_STATE m_AffinityTarget;
};

static TaskApp* App;

/** Root of the window, all clicks end up here. */
class TaskRoot : public HWNDElement
{
public:
    static
    HRESULT
    Create(
        _In_ HWND Window,
        _Out_ unsigned long* DeferCookie,
        _Outptr_ HWNDElement** Result)
    {
        TaskRoot* Root = HNewAndZero<TaskRoot>();

        *Result = Root;
        if (!Root)
            return E_OUTOFMEMORY;
        return Root->Initialize(Window, true, 0, NULL, DeferCookie);
    }

    virtual
    void
    OnEvent(
        _In_ Event* EventInfo)
    {
        if (EventInfo->nStage == GMF_BUBBLED &&
            EventInfo->uidType.m_Value == Button::Click().m_Value)
        {
            EventInfo->fHandled = true;
            App->OnClick(EventInfo->peTarget);
            return;
        }
        HWNDElement::OnEvent(EventInfo);
    }

    virtual
    void
    OnInput(
        _In_ InputEvent* Input)
    {
        if (Input->nStage == GMF_BUBBLED && Input->nDevice == GINPUT_MOUSE &&
            Input->nCode == GMOUSE_UP && ((MouseEvent*)Input)->bButton == GBUTTON_RIGHT)
        {
            App->OnRightClick(Input->peTarget);
        }
        HWNDElement::OnInput(Input);
    }
};

class TaskHost : public NativeHWNDHost
{
public:
    virtual
    HRESULT
    OnMessage(
        _In_ UINT Message,
        _In_ WPARAM WParam,
        _In_ LPARAM LParam,
        _Out_ LRESULT* Result)
    {
        *Result = 0;
        return App->OnMessage(Message, WParam, LParam);
    }
};

TaskApp::TaskApp()
    : m_Instance(NULL), m_Window(NULL), m_Menu(NULL), m_Popups(NULL), m_Host(NULL), m_Root(NULL),
      m_Parser(NULL), m_ProcessList(NULL), m_CompactList(NULL), m_CpuList(NULL),
      m_HistoryList(NULL), m_EventList(NULL), m_DetailsList(NULL), m_ServiceList(NULL),
      m_Graph(NULL), m_Picker(NULL), m_NextEvent(0), m_IsLogPaused(FALSE), m_IsLogChanged(TRUE),
      m_IsUpdateWaiting(FALSE),
      m_IsCompact(FALSE), m_TabStripPos(0), m_IsOnTop(FALSE), m_ShowKernel(FALSE), m_CpuView(OverallView),
      m_Page(ProcessesPage), m_Tile(CpuTile), m_ServiceAge(0), m_ImageBudget(0),
      m_Speed(SPEED_NORMAL), m_SpeedCommand(IDM_SPEED_NORMAL), m_AffinityTarget()
{
    ZeroMemory(m_Tiles, sizeof(m_Tiles));
    for (int i = 0; i < FILTER_COUNT; i++)
        m_Filters[i] = TRUE;
}

/* WINDOW *********************************************************************/

static
void
WINAPI
OnParseError(
    _In_ const wchar_t* Description,
    _In_ const wchar_t* Context,
    _In_ int ErrorCode,
    _In_opt_ void* Data)
{
    OutputDebugStringW(Description);
}

Element*
TaskApp::Find(
    _In_ PCWSTR Name)
{
    return m_Root->FindDescendent(StrToID(Name));
}

void
TaskApp::SetText(
    _In_ PCWSTR Name,
    _In_ const std::wstring& Text)
{
    Element* Target = Find(Name);
    Value* OldValue = NULL;
    PCWSTR Old;
    BOOL IsSame;

    if (!Target)
        return;

    /* Equal text would only cause a new layout */
    Old = Target->GetContentString(&OldValue);
    IsSame = Old && Text == Old;
    if (OldValue)
        OldValue->Release();
    if (!IsSame)
        Target->SetContentString(Text.c_str());
}

void
TaskApp::Show(
    _In_ PCWSTR Name,
    _In_ bool IsVisible)
{
    Element* Target = Find(Name);

    /* GetVisible also depends on the parents, so it can't tell if this is a change */
    if (Target)
        Target->SetVisible(IsVisible);
}

HRESULT
TaskApp::FindElements()
{
    m_ProcessList = (TaskList*)Find(L"ProcessList");
    m_CompactList = (TaskList*)Find(L"CompactList");
    m_CpuList = (TaskList*)Find(L"CpuList");
    m_HistoryList = (TaskList*)Find(L"HistoryList");
    m_EventList = (TaskList*)Find(L"EventList");
    m_DetailsList = (TaskList*)Find(L"DetailsList");
    m_ServiceList = (TaskList*)Find(L"ServiceList");
    m_Graph = (TaskGraph*)Find(L"PerfGraph");
    m_Picker = (ProcessorPicker*)Find(L"AffinityPicker");
    for (int i = 0; i < TILE_COUNT; i++)
    {
        m_Tiles[i] = (TaskTile*)Find(Print(L"Tile%d", i).c_str());
        if (!m_Tiles[i])
            return E_FAIL;
    }

    if (!m_ProcessList || !m_CompactList || !m_CpuList || !m_HistoryList || !m_EventList ||
        !m_DetailsList || !m_ServiceList || !m_Graph || !m_Picker)
    {
        return E_FAIL;
    }
    return S_OK;
}

void
TaskApp::AddColumns()
{
    std::vector<std::wstring> Groups(3);

    m_CompactList->AddColumn(IDS_NAME, 0, FALSE, FALSE);
    m_CompactList->SetHeaderVisible(FALSE);
    m_CompactList->SetRowHeight(28);
    m_CompactList->SetSort(0, FALSE);

    m_ProcessList->AddColumn(IDS_NAME, 0, FALSE, FALSE);
    m_ProcessList->AddColumn(IDS_STATUS, 110, FALSE, FALSE);
    m_ProcessList->AddColumn(IDS_CPU, 76, TRUE, TRUE);
    m_ProcessList->AddColumn(IDS_MEMORY, 90, TRUE, TRUE);
    m_ProcessList->AddColumn(IDS_IO, 106, TRUE, TRUE);
    m_ProcessList->SetGroups(Groups);
    m_ProcessList->SetSort(0, FALSE);

    m_CpuList->AddColumn(IDS_CPU, 40, TRUE, FALSE);
    m_CpuList->AddColumn(IDS_CORE, 42, TRUE, FALSE);
    m_CpuList->AddColumn(IDS_NODE, 44, TRUE, FALSE);
    m_CpuList->AddColumn(IDS_LOAD, 58, TRUE, TRUE);
    m_CpuList->AddColumn(IDS_KERNEL, 58, TRUE, TRUE);
    m_CpuList->AddColumn(IDS_DPC, 54, TRUE, TRUE);
    m_CpuList->AddColumn(IDS_IRQ, 54, TRUE, TRUE);
    m_CpuList->AddColumn(IDS_SWITCHES, 74, TRUE, FALSE);
    m_CpuList->AddColumn(IDS_IRQS, 56, TRUE, FALSE);
    m_CpuList->AddColumn(IDS_DPCS, 56, TRUE, FALSE);
    m_CpuList->AddColumn(IDS_IDLE_CYCLES, 96, TRUE, FALSE);
    m_CpuList->SetSort(0, FALSE);

    m_HistoryList->AddColumn(IDS_NAME, 0, FALSE, FALSE);
    m_HistoryList->AddColumn(IDS_CPU_TIME, 76, TRUE, TRUE);
    m_HistoryList->AddColumn(IDS_RUNNING_COUNT, 62, TRUE, FALSE);
    m_HistoryList->AddColumn(IDS_LAUNCHES, 66, TRUE, FALSE);
    m_HistoryList->AddColumn(IDS_EXITS, 50, TRUE, FALSE);
    m_HistoryList->AddColumn(IDS_THREADS_STARTED, 96, TRUE, FALSE);
    m_HistoryList->AddColumn(IDS_THREAD_CPUS, 86, FALSE, FALSE);
    m_HistoryList->AddColumn(IDS_IMAGES_LOADED, 98, TRUE, FALSE);
    m_HistoryList->AddColumn(IDS_LAST_EXIT, 94, FALSE, FALSE);
    m_HistoryList->SetSort(1, TRUE);

    m_EventList->AddColumn(IDS_TIME, 92, TRUE, FALSE);
    m_EventList->AddColumn(IDS_CPU, 44, TRUE, FALSE);
    m_EventList->AddColumn(IDS_EVENT, 106, FALSE, FALSE);
    m_EventList->AddColumn(IDS_PROCESS, 140, FALSE, FALSE);
    m_EventList->AddColumn(IDS_PID, 56, TRUE, FALSE);
    m_EventList->AddColumn(IDS_DETAILS, 0, FALSE, FALSE);
    m_EventList->SetSort(0, TRUE);

    m_DetailsList->AddColumn(IDS_NAME, 0, FALSE, FALSE);
    m_DetailsList->AddColumn(IDS_PID, 56, TRUE, FALSE);
    m_DetailsList->AddColumn(IDS_STATUS, 92, FALSE, FALSE);
    m_DetailsList->AddColumn(IDS_USER, 80, FALSE, FALSE);
    m_DetailsList->AddColumn(IDS_SESSION, 60, TRUE, FALSE);
    m_DetailsList->AddColumn(IDS_CPU, 40, TRUE, FALSE);
    m_DetailsList->AddColumn(IDS_CPU_TIME, 68, TRUE, FALSE);
    m_DetailsList->AddColumn(IDS_MEMORY, 78, TRUE, FALSE);
    m_DetailsList->AddColumn(IDS_THREADS, 62, TRUE, FALSE);
    m_DetailsList->AddColumn(IDS_HANDLES, 62, TRUE, FALSE);
    m_DetailsList->AddColumn(IDS_PRIORITY, 92, FALSE, FALSE);
    m_DetailsList->AddColumn(IDS_AFFINITY, 64, FALSE, FALSE);
    m_DetailsList->SetSort(0, FALSE);

    m_ServiceList->AddColumn(IDS_NAME, 150, FALSE, FALSE);
    m_ServiceList->AddColumn(IDS_PID, 56, TRUE, FALSE);
    m_ServiceList->AddColumn(IDS_DESCRIPTION, 0, FALSE, FALSE);
    m_ServiceList->AddColumn(IDS_STATUS, 90, FALSE, FALSE);
    m_ServiceList->SetSort(0, FALSE);

    m_ProcessList->SetOwner(this);
    m_CompactList->SetOwner(this);
    m_DetailsList->SetOwner(this);
    m_ServiceList->SetOwner(this);
}

HRESULT
TaskApp::Start(
    _In_ HINSTANCE Instance,
    _In_ int ShowCommand)
{
    unsigned long DeferCookie = 0;
    Element* Main = NULL;
    HRESULT hr;

    m_Instance = Instance;
    if (!m_Sampler.Initialize())
        return E_FAIL;
    if (m_Sampler.Cpus.size() > 1)
        m_CpuView = LogicalView;
    m_NodeLoad.resize(m_Sampler.NodeCount);
    m_NodeKernel.resize(m_Sampler.NodeCount);

    m_Host = HNewAndZero<TaskHost>();
    if (!m_Host)
        return E_OUTOFMEMORY;

    hr = m_Host->Initialize(WINDOW_CLASS, GetText(IDS_TITLE).c_str(), NULL,
                            LoadIconW(Instance, MAKEINTRESOURCEW(IDI_TASKMGR)), CW_USEDEFAULT,
                            CW_USEDEFAULT, Scale(NORMAL_WIDTH), Scale(NORMAL_HEIGHT), 0,
                            WS_OVERLAPPEDWINDOW, Instance, 0);
    m_Window = m_Host->GetHWND();
    if (FAILED(hr) || !m_Window)
        return FAILED(hr) ? hr : E_FAIL;
    ResizeWindow(NORMAL_WIDTH, NORMAL_HEIGHT);

    m_Menu = LoadMenuW(Instance, MAKEINTRESOURCEW(IDR_MAIN));
    m_Popups = LoadMenuW(Instance, MAKEINTRESOURCEW(IDR_POPUPS));
    SetMenu(m_Window, m_Menu);
    CheckMenuRadioItem(m_Menu, IDM_SPEED_HIGH, IDM_SPEED_PAUSED, m_SpeedCommand, MF_BYCOMMAND);
    CheckGraphItems();

    hr = DUIXmlParser::Create(&m_Parser, NULL, NULL, OnParseError, NULL);
    if (SUCCEEDED(hr))
        hr = m_Parser->SetXMLFromResource(IDR_MARKUP, Instance, Instance);
    if (SUCCEEDED(hr))
        hr = TaskRoot::Create(m_Window, &DeferCookie, &m_Root);
    if (SUCCEEDED(hr))
        hr = m_Parser->CreateElement(L"TaskMain", m_Root, NULL, NULL, &Main);
    if (SUCCEEDED(hr))
        hr = FindElements();
    if (FAILED(hr))
        return hr;

    AddColumns();
    m_TabStripPos = Find(L"TabStrip")->GetLayoutPos();
    m_TilePos = m_Tiles[CpuTile]->GetLayoutPos();
    m_Root->SetFontFace(GetTaskFontFace());
    for (int i = 0; i < FILTER_COUNT; i++)
        Find(Print(L"Filter%d", i).c_str())->SetSelected(true);

    /* The rates need two samples */
    m_Sampler.Sample(FALSE, FALSE);
    ShowTile(CpuTile);
    SetCompact(FALSE);

    m_Root->SetVisible(true);
    m_Root->EndDefer(DeferCookie);
    m_Host->Host(m_Root);
    m_Host->ShowWindow(ShowCommand);

    m_Events.Start(m_Window, WM_KERNEL_EVENTS);
    SetTimer(m_Window, TIMER_SAMPLE, m_Speed, NULL);
    return S_OK;
}

void
TaskApp::Finish()
{
    std::map<std::wstring, IMAGE_INFO>::iterator Image;

    m_Events.Stop();
    for (Image = m_Images.begin(); Image != m_Images.end(); ++Image)
    {
        if (Image->second.Icon)
            DestroyIcon(Image->second.Icon);
    }
    if (m_Popups)
        DestroyMenu(m_Popups);
}

HRESULT
TaskApp::OnMessage(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    switch (Message)
    {
        case WM_TIMER:
            if (WParam == TIMER_PROCESSES)
            {
                KillTimer(m_Window, TIMER_PROCESSES);
                m_IsUpdateWaiting = FALSE;
                m_Sampler.UpdateProcesses(m_Page == DetailsPage);
                Refresh();
                return S_OK;
            }
            if (WParam != TIMER_SAMPLE)
                break;
            Sample();
            return S_OK;

        case WM_KERNEL_EVENTS:
            TakeEvents();
            return S_OK;

        case WM_COMMAND:
            OnCommand(LOWORD(WParam));
            return S_OK;

        case WM_MOUSEWHEEL:
        {
            TaskList* List = GetActiveList();

            if (List)
                List->Wheel(GET_WHEEL_DELTA_WPARAM(WParam));
            return S_OK;
        }

        case WM_GETMINMAXINFO:
        {
            MINMAXINFO* Info = (MINMAXINFO*)LParam;

            Info->ptMinTrackSize.x = Scale(m_IsCompact ? 320 : 640);
            Info->ptMinTrackSize.y = Scale(m_IsCompact ? 240 : 420);
            return S_OK;
        }

        case WM_DESTROY:
            KillTimer(m_Window, TIMER_SAMPLE);
            KillTimer(m_Window, TIMER_PROCESSES);
            break;
    }
    return S_FALSE;
}

void
TaskApp::ShowPage(
    _In_ int Page)
{
    unsigned long DeferCookie;

    m_Page = Page;
    m_Root->StartDefer(&DeferCookie);
    Show(L"CompactList", m_IsCompact != FALSE);
    for (int i = 0; i < PageCount; i++)
    {
        Show(Print(L"Page%d", i).c_str(), !m_IsCompact && i == Page);
        Find(Print(L"Tab%d", i).c_str())->SetSelected(i == Page);
    }
    m_Root->EndDefer(DeferCookie);

    /* These are only sampled while they are shown */
    if (Page == DetailsPage)
        m_Sampler.UpdateProcesses(TRUE);
    m_ServiceAge = 0;
    m_IsLogChanged = TRUE;
    Refresh();
}

void
TaskApp::ShowTile(
    _In_ int Tile)
{
    m_Tile = Tile;
    for (int i = 0; i < TILE_COUNT; i++)
        m_Tiles[i]->SetSelected(i == Tile);
    Show(L"PerfGraph", Tile != ProcessorsTile);
    Show(L"CpuList", Tile == ProcessorsTile);
    Show(L"PerfSpanBar", Tile != ProcessorsTile);
    RefreshPerformance();
}

/** Resizes the window and keeps all of it inside the work area of its monitor. */
void
TaskApp::ResizeWindow(
    _In_ int Width,
    _In_ int Height)
{
    MONITORINFO Monitor = { sizeof(Monitor) };
    RECT Window;

    GetWindowRect(m_Window, &Window);
    Width = Scale(Width);
    Height = Scale(Height);
    if (GetMonitorInfoW(MonitorFromWindow(m_Window, MONITOR_DEFAULTTONEAREST), &Monitor))
    {
        const RECT& Area = Monitor.rcWork;

        Width = Least(Width, (int)(Area.right - Area.left));
        Height = Least(Height, (int)(Area.bottom - Area.top));
        Window.left = Most(Area.left, Least(Window.left, (LONG)(Area.right - Width)));
        Window.top = Most(Area.top, Least(Window.top, (LONG)(Area.bottom - Height)));
    }
    SetWindowPos(m_Window, NULL, Window.left, Window.top, Width, Height,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

void
TaskApp::SetCompact(
    _In_ BOOL IsCompact)
{
    BOOL IsChanged = (IsCompact != m_IsCompact);

    m_IsCompact = IsCompact;
    Show(L"TabStrip", !IsCompact);
    if (IsChanged)
        Find(L"TabStrip")->SetLayoutPos(IsCompact ? ROSUI_LP_NONE : m_TabStripPos);
    SetText(L"ToggleDetails", GetText(IsCompact ? IDS_MORE : IDS_FEWER));
    SetMenu(m_Window, IsCompact ? NULL : m_Menu);
    if (IsChanged)
        ResizeWindow(IsCompact ? 380 : NORMAL_WIDTH, IsCompact ? 340 : NORMAL_HEIGHT);
    ShowPage(m_Page);
}

/** Checks the kind of the processor graph in the menu bar and in the graph menu. */
void
TaskApp::CheckGraphItems()
{
    HMENU Menus[] = { m_Menu, m_Popups };

    for (int i = 0; i < 2; i++)
    {
        CheckMenuRadioItem(Menus[i], IDM_GRAPH_OVERALL, IDM_GRAPH_NODES,
                           IDM_GRAPH_OVERALL + m_CpuView, MF_BYCOMMAND);
        CheckMenuItem(Menus[i], IDM_GRAPH_KERNEL, m_ShowKernel ? MF_CHECKED : MF_UNCHECKED);
    }
}

void
TaskApp::SetSpeed(
    _In_ UINT Command)
{
    static const UINT Speeds[] = { SPEED_HIGH, SPEED_NORMAL, SPEED_LOW, 0 };

    m_SpeedCommand = Command;
    CheckMenuRadioItem(m_Menu, IDM_SPEED_HIGH, IDM_SPEED_PAUSED, Command, MF_BYCOMMAND);
    if (Speeds[Command - IDM_SPEED_HIGH])
    {
        m_Speed = Speeds[Command - IDM_SPEED_HIGH];
        SetTimer(m_Window, TIMER_SAMPLE, m_Speed, NULL);
    }
    else
    {
        KillTimer(m_Window, TIMER_SAMPLE);
    }
    RefreshPerformance();
}

/** Enables the end button for the pages that have processes. */
void
TaskApp::UpdateCommands()
{
    bool HasProcesses = m_IsCompact || m_Page == ProcessesPage || m_Page == DetailsPage;
    Element* EndButton = Find(L"EndTask");
    PPROCESS_STATE Process = GetSelectedProcess();
    bool IsEnabled = Process && Process->ProcessId > 4;

    Show(L"EndTask", HasProcesses);
    if (EndButton->GetEnabled() != IsEnabled)
        EndButton->SetEnabled(IsEnabled);
}

/* SAMPLES AND EVENTS *********************************************************/

static
BOOL
CALLBACK
FindAppWindow(
    _In_ HWND Window,
    _In_ LPARAM Parameter)
{
    PWINDOW_SEARCH Search = (PWINDOW_SEARCH)Parameter;
    DWORD ProcessId = 0;

    if (!IsWindowVisible(Window) || GetWindow(Window, GW_OWNER) ||
        (GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) ||
        !GetWindowTextLengthW(Window) || Window == GetShellWindow())
    {
        return TRUE;
    }

    GetWindowThreadProcessId(Window, &ProcessId);
    if (Search->Windows.find(ProcessId) == Search->Windows.end())
        Search->Windows[ProcessId] = Window;
    return TRUE;
}

void
TaskApp::Sample()
{
    std::map<ULONG, PROCESS_STATE>::iterator Item;
    std::map<std::wstring, APP_RECORD>::iterator Record;

    m_Sampler.Sample(m_Page == DetailsPage && !m_IsCompact,
                     m_Page == PerformancePage && m_Tile == ProcessorsTile && !m_IsCompact);
    m_Graph->Advance();

    for (ULONG Node = 0; Node < m_Sampler.NodeCount; Node++)
    {
        double Load = 0, Kernel = 0;
        int Count = 0;

        for (size_t i = 0; i < m_Sampler.Cpus.size(); i++)
        {
            if (m_Sampler.Cpus[i].Node != Node)
                continue;
            Load += m_Sampler.Cpus[i].Load;
            Kernel += m_Sampler.Cpus[i].Kernel;
            Count++;
        }
        m_NodeLoad[Node].Push(Count ? Load / Count : 0);
        m_NodeKernel[Node].Push(Count ? Kernel / Count : 0);
    }

    for (Record = m_Apps.begin(); Record != m_Apps.end(); ++Record)
        Record->second.Running = 0;
    for (Item = m_Sampler.Processes.begin(); Item != m_Sampler.Processes.end(); ++Item)
    {
        PAPP_RECORD Known;

        m_Names[Item->first] = Item->second.Name;
        if (!Item->first)
            continue;
        Known = GetApp(Item->second.Name);
        Known->Running++;
        Known->CpuTime += Item->second.CpuDelta;
    }

    RecordChanges();
    Refresh();
}

void
TaskApp::Refresh()
{
    WINDOW_SEARCH Search;

    m_ImageBudget = NEW_IMAGES_PER_TICK;
    EnumWindows(FindAppWindow, (LPARAM)&Search);
    m_Windows.swap(Search.Windows);

    if (m_IsCompact)
    {
        RefreshProcesses(m_CompactList, TRUE);
        UpdateCommands();
        return;
    }

    switch (m_Page)
    {
        case ProcessesPage:
            RefreshProcesses(m_ProcessList, FALSE);
            break;

        case PerformancePage:
            RefreshPerformance();
            break;

        case HistoryPage:
            RefreshHistory();
            break;

        case EventsPage:
            RefreshEvents();
            break;

        case DetailsPage:
            RefreshDetails();
            break;

        case ServicesPage:
            RefreshServices();
            break;
    }
    UpdateCommands();
}

std::wstring
TaskApp::GetProcessName(
    _In_ ULONG ProcessId)
{
    std::map<ULONG, std::wstring>::iterator Item = m_Names.find(ProcessId);

    return (Item == m_Names.end()) ? std::wstring() : Item->second;
}

PAPP_RECORD
TaskApp::GetApp(
    _In_ const std::wstring& Name)
{
    std::pair<std::map<std::wstring, APP_RECORD>::iterator, bool> Entry =
        m_Apps.insert(std::make_pair(LowerCase(Name), APP_RECORD()));

    if (Entry.second)
        Entry.first->second.Name = Name;
    return &Entry.first->second;
}

/** Adds an event to the log and to the history of its program. */
void
TaskApp::Record(
    _In_ const KERNEL_EVENT& Event)
{
    LOG_ENTRY Entry;
    PAPP_RECORD Program;

    if (Event.Source == ProcessSource && !Event.Name.empty())
        m_Names[Event.ProcessId] = Event.Name;

    Entry.Event = Event;
    Entry.ProcessName = GetProcessName(Event.ProcessId);
    Entry.ParentName = (Event.Source == ProcessSource) ? GetProcessName(Event.ParentId) : L"";

    /* What was already there when the session started is no news */
    if (Event.Action == RunningAction)
        return;

    if (!Entry.ProcessName.empty())
    {
        Program = GetApp(Entry.ProcessName);
        if (Event.Source == ProcessSource && Event.Action == StartAction)
        {
            Program->Launches++;
        }
        else if (Event.Source == ProcessSource)
        {
            Program->Exits++;
            Program->LastExit = Event.ExitStatus;
        }
        else if (Event.Source == ImageSource && Event.Action == StartAction)
        {
            Program->Images++;
        }
        else if (Event.Source == ThreadSource && Event.Action == StartAction)
        {
            Program->Threads++;
            if (Event.Processor < sizeof(Program->ThreadCpus) * 8)
                Program->ThreadCpus |= (ULONG_PTR)1 << Event.Processor;
        }
    }

    if (m_IsLogPaused)
        return;
    Entry.Number = m_NextEvent++;
    m_Log.push_back(Entry);
    if (m_Log.size() > MAX_EVENTS)
        m_Log.pop_front();
    m_IsLogChanged = TRUE;
}

void
TaskApp::TakeEvents()
{
    std::vector<KERNEL_EVENT> Events;
    BOOL HasProcess = FALSE;

    m_Events.Take(Events);
    for (size_t i = 0; i < Events.size(); i++)
    {
        Record(Events[i]);
        HasProcess |= (Events[i].Source == ProcessSource && Events[i].Action != RunningAction);
    }

    /* Processes appear and disappear with their event, not with the next tick */
    if (m_SpeedCommand != IDM_SPEED_PAUSED && HasProcess && !m_IsUpdateWaiting &&
        (m_IsCompact || m_Page == ProcessesPage || m_Page == DetailsPage))
    {
        m_IsUpdateWaiting = TRUE;
        SetTimer(m_Window, TIMER_PROCESSES, PROCESS_DELAY, NULL);
    }
    else if (m_Page == EventsPage)
    {
        RefreshEvents();
    }
}

/** Without the kernel logger, the samples tell which processes came and went. */
void
TaskApp::RecordChanges()
{
    if (m_Events.IsActive())
        return;

    for (size_t i = 0; i < m_Sampler.Changes.size(); i++)
    {
        const PROCESS_CHANGE& Change = m_Sampler.Changes[i];
        KERNEL_EVENT Event = KERNEL_EVENT();

        Event.Source = ProcessSource;
        Event.Action = Change.IsStart ? StartAction : EndAction;
        Event.Processor = UNKNOWN_PROCESSOR;
        Event.ProcessId = Change.ProcessId;
        Event.ParentId = Change.ParentId;
        Event.Name = Change.Name;
        Event.ExitStatus = STILL_ACTIVE;
        GetSystemTimeAsFileTime((FILETIME*)&Event.Time);
        Record(Event);
    }
}

/* PAGES **********************************************************************/

const IMAGE_INFO*
TaskApp::GetImage(
    _In_ const std::wstring& Path)
{
    static const IMAGE_INFO Empty = {};
    std::map<std::wstring, IMAGE_INFO>::iterator Known = m_Images.find(Path);
    std::vector<UCHAR> Version;
    IMAGE_INFO Info = {};
    PWSTR Description;
    PWORD Language;
    DWORD Size, Ignored;
    UINT Length;

    if (Known != m_Images.end())
        return &Known->second;
    if (Path.empty() || m_ImageBudget <= 0)
        return &Empty;
    m_ImageBudget--;

    ExtractIconExW(Path.c_str(), 0, NULL, &Info.Icon, 1);
    Size = GetFileVersionInfoSizeW(Path.c_str(), &Ignored);
    if (Size)
    {
        Version.resize(Size);
        if (GetFileVersionInfoW(Path.c_str(), 0, Size, &Version[0]) &&
            VerQueryValueW(&Version[0], L"\\VarFileInfo\\Translation", (PVOID*)&Language,
                           &Length) && Length >= 2 * sizeof(WORD))
        {
            std::wstring Query = Print(L"\\StringFileInfo\\%04x%04x\\FileDescription",
                                       Language[0], Language[1]);

            if (VerQueryValueW(&Version[0], Query.c_str(), (PVOID*)&Description, &Length) &&
                Length)
            {
                Info.Description = Description;
            }
        }
    }
    return &(m_Images[Path] = Info);
}

void
TaskApp::RefreshProcesses(
    _In_ TaskList* List,
    _In_ BOOL IsCompact)
{
    std::map<ULONG, PROCESS_STATE>::iterator Item;
    std::vector<std::wstring> Groups;
    std::vector<LIST_ROW> Rows;
    ULONG Counts[3] = {};
    double MemoryLoad;

    for (Item = m_Sampler.Processes.begin(); Item != m_Sampler.Processes.end(); ++Item)
    {
        const PROCESS_STATE& Process = Item->second;
        std::map<ULONG, HWND>::iterator Window = m_Windows.find(Item->first);
        BOOL IsApp = (Window != m_Windows.end());
        const IMAGE_INFO* Image;
        LIST_ROW Row;

        /* The idle process is free time, not a program */
        if (!Item->first || (IsCompact && !IsApp))
            continue;

        Image = GetImage(Process.Path);
        Row.Key = ProcessKey(Process);
        Row.Group = IsApp ? 0 : Process.IsSystemAccount ? 2 : 1;
        Row.Icon = Image->Icon ? Image->Icon : LoadIconW(NULL, IDI_APPLICATION);
        Row.Cells.push_back(TextCell(Image->Description.empty() ? Process.Name :
                                                                  Image->Description));
        if (IsCompact)
        {
            WCHAR Title[256];

            if (GetWindowTextW(Window->second, Title, _countof(Title)))
                Row.Cells[0].Text = Title;
        }
        else
        {
            BOOL IsHung = IsApp && IsHungAppWindow(Window->second);

            Row.Cells.push_back(TextCell(IsHung ? GetText(IDS_NOT_RESPONDING) : L""));
            Row.Cells.push_back(PercentCell(Process.Cpu));
            Row.Cells.push_back(NumberCell(FormatSize((double)Process.WorkingSet),
                                           (double)Process.WorkingSet,
                                           4.0 * Process.WorkingSet / m_Sampler.Memory.Total));
            Row.Cells.push_back(NumberCell(FormatRate(Process.IoRate), Process.IoRate,
                                           Process.IoRate / (32 * MB)));
        }
        Counts[Row.Group]++;
        Rows.push_back(Row);
    }

    if (!IsCompact)
    {
        Groups.push_back(PrintId(IDS_GROUP_APPS, Counts[0]));
        Groups.push_back(PrintId(IDS_GROUP_BACKGROUND, Counts[1]));
        Groups.push_back(PrintId(IDS_GROUP_SYSTEM, Counts[2]));
        List->SetGroups(Groups);

        MemoryLoad = 100.0 * (m_Sampler.Memory.Total - m_Sampler.Memory.Available) /
                     m_Sampler.Memory.Total;
        List->SetTotal(2, Print(L"%.0f%%", m_Sampler.Load));
        List->SetTotal(3, Print(L"%.0f%%", MemoryLoad));
        List->SetTotal(4, FormatRate(m_Sampler.Io.ReadBytes + m_Sampler.Io.WriteBytes));
    }
    List->SetRows(Rows);
}

void
TaskApp::SetStat(
    _In_ int Index,
    _In_ UINT LabelId,
    _In_ const std::wstring& Text)
{
    SetText(Print(L"StatLabel%d", Index).c_str(), GetText(LabelId));
    SetText(Print(L"StatValue%d", Index).c_str(), Text);
}

void
TaskApp::SetInfo(
    _In_ int Index,
    _In_ UINT LabelId,
    _In_ const std::wstring& Text)
{
    SetText(Print(L"InfoLabel%d", Index).c_str(), LabelId ? GetText(LabelId) : L"");
    SetText(Print(L"InfoValue%d", Index).c_str(), Text);
}

static
std::wstring
GetDiskTitle(
    _In_ ULONG Number,
    _In_ const DISK_STATE& Disk)
{
    std::wstring Title = PrintId(IDS_TILE_DISK, Number);

    return Disk.Letters.empty() ? Title : Title + L" (" + Disk.Letters + L")";
}

void
TaskApp::RefreshPerformance()
{
    const MEMORY_STATE& Memory = m_Sampler.Memory;
    std::map<ULONG, DISK_STATE>::iterator Item;
    double MemoryUsed = (double)(Memory.Total - Memory.Available);
    double Highest = 0, Lowest = 100, Interrupts = 0, Dpcs = 0;
    std::wstring Speed, Title, Device, Maximum = L"100%";
    std::vector<GRAPH_CELL> Cells;
    GRAPH_CELL Cell = GRAPH_CELL();
    UINT TitleId = IDS_TILE_CPU, CaptionId = IDS_UTILIZATION;
    unsigned long DeferCookie;
    size_t Busiest = 0;

    for (size_t i = 0; i < m_Sampler.Cpus.size(); i++)
    {
        const CPU_STATE& Cpu = m_Sampler.Cpus[i];

        if (Cpu.Load > Highest)
        {
            Highest = Cpu.Load;
            Busiest = i;
        }
        Lowest = Least(Lowest, Cpu.Load);
        Interrupts += Cpu.InterruptsPerSecond;
        Dpcs += Cpu.DpcsPerSecond;
    }

    Speed = Print(L"%.2f GHz", m_Sampler.SpeedMHz / 1000.0);

    m_Root->StartDefer(&DeferCookie);
    m_Tiles[CpuTile]->Update(CpuGraph, GetText(IDS_TILE_CPU),
                             Print(L"%.0f%%  ", m_Sampler.Load) + Speed,
                             &m_Sampler.LoadHistory, 100);
    m_Tiles[MemoryTile]->Update(MemoryGraph, GetText(IDS_TILE_MEMORY),
                                Print(L"%.1f/%.1f GB (%.0f%%)", MemoryUsed / GB,
                                      Memory.Total / GB, 100 * MemoryUsed / Memory.Total),
                                &m_Sampler.MemoryHistory, 100);
    for (int i = 0; i < DISK_TILE_COUNT; i++)
    {
        TaskTile* Tile = m_Tiles[DiskTile + i];

        Item = m_Sampler.Disks.find(i);
        Tile->SetVisible(Item != m_Sampler.Disks.end());
        Tile->SetLayoutPos(Item != m_Sampler.Disks.end() ? m_TilePos : ROSUI_LP_NONE);
        if (Item != m_Sampler.Disks.end())
        {
            Tile->Update(IoGraph, GetDiskTitle(i, Item->second),
                         Print(L"%.0f%%  ", Item->second.Active) +
                         FormatRate(Item->second.ReadBytes + Item->second.WriteBytes),
                         &Item->second.ActiveHistory, 100);
        }
        else if (m_Tile == DiskTile + i)
        {
            /* The disk is gone */
            ShowTile(CpuTile);
            m_Root->EndDefer(DeferCookie);
            return;
        }
    }
    m_Tiles[ProcessorsTile]->Update(KernelGraph, GetText(IDS_TILE_PROCESSORS),
                                    Print(L"%.0f ", m_Sampler.SwitchesPerSecond) +
                                    GetText(IDS_SWITCHES),
                                    &m_Sampler.SwitchHistory,
                                    Most(m_Sampler.SwitchHistory.GetMaximum() * 1.1, 1000.0));

    Cell.Maximum = 100;
    switch (m_Tile)
    {
        case CpuTile:
        {
            Device = m_Sampler.BrandString;
            if (m_CpuView == LogicalView)
            {
                CaptionId = IDS_CPU_UTILIZATION;
                for (size_t i = 0; i < m_Sampler.Cpus.size(); i++)
                {
                    Cell.Values = &m_Sampler.Cpus[i].LoadHistory;
                    Cell.Second = m_ShowKernel ? &m_Sampler.Cpus[i].KernelHistory : NULL;
                    Cell.Caption = Print(L"CPU %u", (UINT)i);
                    Cells.push_back(Cell);
                }
            }
            else if (m_CpuView == NodeView)
            {
                CaptionId = IDS_NODE_UTILIZATION;
                for (size_t i = 0; i < m_NodeLoad.size(); i++)
                {
                    Cell.Values = &m_NodeLoad[i];
                    Cell.Second = m_ShowKernel ? &m_NodeKernel[i] : NULL;
                    Cell.Caption = PrintId(IDS_NODE_CAPTION, (UINT)i);
                    Cells.push_back(Cell);
                }
            }
            else
            {
                Cell.Values = &m_Sampler.LoadHistory;
                Cell.Second = m_ShowKernel ? &m_Sampler.KernelHistory : NULL;
                Cells.push_back(Cell);
            }
            m_Graph->SetCells(CpuGraph, Cells);

            SetStat(0, IDS_USED, Print(L"%.0f%%", m_Sampler.Load));
            SetStat(1, IDS_SPEED, Speed);
            SetStat(2, IDS_UPTIME, FormatDuration(m_Sampler.UpTime, TRUE));
            SetStat(3, IDS_PROCESSES, Print(L"%u", (UINT)m_Sampler.Processes.size()));
            SetStat(4, IDS_THREADS, Print(L"%lu", m_Sampler.ThreadCount));
            SetStat(5, IDS_HANDLES, Print(L"%lu", m_Sampler.HandleCount));
            SetInfo(0, IDS_CORES, Print(L"%lu", m_Sampler.CoreCount));
            SetInfo(1, IDS_LOGICAL, Print(L"%u", (UINT)m_Sampler.Cpus.size()));
            SetInfo(2, IDS_NODES, Print(L"%lu", m_Sampler.NodeCount));
            SetInfo(3, IDS_KERNEL_TIME, Print(L"%.0f%%", m_Sampler.Kernel));
            SetInfo(4, IDS_BUSIEST, Print(L"CPU %u (%.0f%%)", (UINT)Busiest, Highest));
            break;
        }

        case MemoryTile:
        {
            TitleId = IDS_TILE_MEMORY;
            CaptionId = IDS_MEMORY_USAGE;
            Device = FormatSize((double)Memory.Total);
            Maximum = Device;
            Cell.Values = &m_Sampler.MemoryHistory;
            Cells.push_back(Cell);
            m_Graph->SetCells(MemoryGraph, Cells);

            SetStat(0, IDS_IN_USE, FormatSize(MemoryUsed));
            SetStat(1, IDS_AVAILABLE, FormatSize((double)Memory.Available));
            SetStat(2, IDS_CACHED, FormatSize((double)Memory.Cached));
            SetStat(3, IDS_COMMITTED, FormatSize((double)Memory.Committed));
            SetStat(4, IDS_PAGED_POOL, FormatSize((double)Memory.PagedPool));
            SetStat(5, IDS_NONPAGED_POOL, FormatSize((double)Memory.NonPagedPool));
            SetInfo(0, IDS_COMMIT_LIMIT, FormatSize((double)Memory.CommitLimit));
            SetInfo(1, IDS_FAULTS, Print(L"%.0f", Memory.FaultsPerSecond));
            for (int i = 2; i < INFO_COUNT; i++)
                SetInfo(i, 0, L"");
            break;
        }

        case ProcessorsTile:
        {
            TitleId = IDS_TILE_PROCESSORS;
            CaptionId = IDS_PER_PROCESSOR;
            Device = m_Sampler.BrandString;
            Maximum.clear();
            RefreshCpuList();

            SetStat(0, IDS_SWITCHES, Print(L"%.0f", m_Sampler.SwitchesPerSecond));
            SetStat(1, IDS_INTERRUPTS, Print(L"%.0f", Interrupts));
            SetStat(2, IDS_DPCS, Print(L"%.0f", Dpcs));
            SetStat(3, IDS_KERNEL_SHARE, Print(L"%.0f%%", m_Sampler.Kernel));
            SetStat(4, IDS_BUSY_CPU, Print(L"CPU %u", (UINT)Busiest));
            SetStat(5, IDS_SPREAD, Print(L"%.0f%%", Most(Highest - Lowest, 0.0)));
            SetInfo(0, IDS_CORES, Print(L"%lu", m_Sampler.CoreCount));
            SetInfo(1, IDS_LOGICAL, Print(L"%u", (UINT)m_Sampler.Cpus.size()));
            SetInfo(2, IDS_NODES, Print(L"%lu", m_Sampler.NodeCount));
            for (int i = 3; i < INFO_COUNT; i++)
                SetInfo(i, 0, L"");
            break;
        }

        default:
        {
            const DISK_STATE& Disk = m_Sampler.Disks[m_Tile - DiskTile];
            double RateMaximum = Most(Disk.RateHistory.GetMaximum() * 1.1, 100 * KB);

            Title = GetDiskTitle(m_Tile - DiskTile, Disk);
            CaptionId = IDS_DISK_ACTIVITY;
            Device = Disk.Model;
            Maximum.clear();

            Cell.Values = &Disk.ActiveHistory;
            Cell.Caption = GetText(IDS_ACTIVE_TIME) + L" (100%)";
            Cells.push_back(Cell);
            Cell.Values = &Disk.RateHistory;
            Cell.Second = &Disk.WriteHistory;
            Cell.Maximum = RateMaximum;
            Cell.Caption = GetText(IDS_TRANSFER_RATE) + L" (" + FormatRate(RateMaximum) + L")";
            Cells.push_back(Cell);
            m_Graph->SetCells(IoGraph, Cells);

            SetStat(0, IDS_ACTIVE_TIME, Print(L"%.0f%%", Disk.Active));
            SetStat(1, IDS_READ, FormatRate(Disk.ReadBytes));
            SetStat(2, IDS_WRITE, FormatRate(Disk.WriteBytes));
            SetStat(3, IDS_RESPONSE_TIME, Print(L"%.1f ms", Disk.ResponseTime));
            SetStat(4, IDS_READS, Print(L"%.0f", Disk.Reads));
            SetStat(5, IDS_WRITES, Print(L"%.0f", Disk.Writes));
            SetInfo(0, IDS_CAPACITY, FormatSize((double)Disk.Size));
            SetInfo(1, IDS_DRIVES, Disk.Letters.empty() ? L"-" : Disk.Letters);
            SetInfo(2, IDS_SYSTEM_DISK, GetText(Disk.IsSystem ? IDS_YES : IDS_NO));
            SetInfo(3, IDS_QUEUE, Print(L"%lu", Disk.QueueDepth));
            for (int i = 4; i < INFO_COUNT; i++)
                SetInfo(i, 0, L"");
            break;
        }
    }

    SetText(L"PerfTitle", Title.empty() ? GetText(TitleId) : Title);
    SetText(L"PerfDevice", Device);
    SetText(L"PerfCaption", GetText(CaptionId));
    SetText(L"PerfMaximum", Maximum);
    SetText(L"PerfSpan", PrintId(IDS_SECONDS, HISTORY_LENGTH * m_Speed / 1000));
    m_Root->EndDefer(DeferCookie);
}

void
TaskApp::RefreshCpuList()
{
    std::vector<LIST_ROW> Rows;

    for (size_t i = 0; i < m_Sampler.Cpus.size(); i++)
    {
        const CPU_STATE& Cpu = m_Sampler.Cpus[i];
        LIST_ROW Row = LIST_ROW();

        Row.Key = i;
        Row.Cells.push_back(CountCell((ULONG)i));
        Row.Cells.push_back(CountCell(Cpu.Core));
        Row.Cells.push_back(CountCell(Cpu.Node));
        Row.Cells.push_back(PercentCell(Cpu.Load));
        Row.Cells.push_back(PercentCell(Cpu.Kernel));
        Row.Cells.push_back(PercentCell(Cpu.Dpc));
        Row.Cells.push_back(PercentCell(Cpu.Interrupt));
        Row.Cells.push_back(CountCell((ULONG)Cpu.SwitchesPerSecond));
        Row.Cells.push_back(CountCell((ULONG)Cpu.InterruptsPerSecond));
        Row.Cells.push_back(CountCell((ULONG)Cpu.DpcsPerSecond));
        if (m_Sampler.HasIdleCycles)
            Row.Cells.push_back(CountCell((ULONG)(Cpu.IdleCyclesPerSecond / 1000000)));
        else
            Row.Cells.push_back(TextCell(L"-"));
        Rows.push_back(Row);
    }
    m_CpuList->SetRows(Rows);
}

void
TaskApp::RefreshHistory()
{
    std::map<std::wstring, APP_RECORD>::iterator Item;
    std::vector<LIST_ROW> Rows;
    ULONG64 Highest = 1;

    for (Item = m_Apps.begin(); Item != m_Apps.end(); ++Item)
        Highest = Most(Highest, Item->second.CpuTime);

    for (Item = m_Apps.begin(); Item != m_Apps.end(); ++Item)
    {
        const APP_RECORD& Program = Item->second;
        LIST_ROW Row = LIST_ROW();

        /* The records are never removed, so their address is a good key */
        Row.Key = (ULONG_PTR)&Program;
        Row.Cells.push_back(TextCell(Program.Name));
        Row.Cells.push_back(NumberCell(FormatDuration(Program.CpuTime / 10000000, FALSE),
                                       (double)Program.CpuTime,
                                       (double)Program.CpuTime / Highest));
        Row.Cells.push_back(CountCell(Program.Running));
        Row.Cells.push_back(CountCell(Program.Launches));
        Row.Cells.push_back(CountCell(Program.Exits));
        Row.Cells.push_back(CountCell(Program.Threads));
        Row.Cells.push_back(TextCell(FormatMask(Program.ThreadCpus)));
        Row.Cells.push_back(CountCell(Program.Images));
        Row.Cells.push_back(TextCell((Program.Exits && Program.LastExit != STILL_ACTIVE) ?
                                     Print(L"0x%08lx", Program.LastExit) : L""));
        Rows.push_back(Row);
    }
    m_HistoryList->SetRows(Rows);
}

static
std::wstring
DescribeEvent(
    _In_ const LOG_ENTRY& Entry,
    _Out_ PUINT NameId)
{
    const KERNEL_EVENT& Event = Entry.Event;
    BOOL IsStart = (Event.Action == StartAction);

    switch (Event.Source)
    {
        case ProcessSource:
            *NameId = IsStart ? IDS_EVENT_PROCESS_START : IDS_EVENT_PROCESS_END;
            if (!IsStart)
                return (Event.ExitStatus == STILL_ACTIVE) ? L"" :
                       PrintId(IDS_EVENT_EXIT_CODE, Event.ExitStatus);
            if (!Event.CommandLine.empty())
                return Event.CommandLine;
            return PrintId(IDS_EVENT_PARENT, Entry.ParentName.c_str(), Event.ParentId);

        case ThreadSource:
            *NameId = IsStart ? IDS_EVENT_THREAD_START : IDS_EVENT_THREAD_END;
            return PrintId(IDS_EVENT_THREAD, Event.ThreadId, Event.Address);

        default:
            *NameId = IsStart ? IDS_EVENT_IMAGE_LOAD : IDS_EVENT_IMAGE_UNLOAD;
            return PrintId(IDS_EVENT_IMAGE, Event.Name.c_str(), Event.Address);
    }
}

void
TaskApp::RefreshEvents()
{
    std::vector<LIST_ROW> Rows;

    if (m_Events.IsActive())
        SetText(L"TraceState", PrintId(IDS_TRACE_ACTIVE, (UINT)m_Log.size(), m_Events.GetDropped()));
    else if (m_Events.GetError())
        SetText(L"TraceState", PrintId(IDS_TRACE_FAILED, m_Events.GetError()));
    else
        SetText(L"TraceState", GetText(IDS_TRACE_WAITING));

    if (!m_IsLogChanged)
        return;
    m_IsLogChanged = FALSE;

    for (size_t i = 0; i < m_Log.size(); i++)
    {
        const LOG_ENTRY& Entry = m_Log[i];
        const KERNEL_EVENT& Event = Entry.Event;
        LIST_ROW Row = LIST_ROW();
        SYSTEMTIME Time = {};
        std::wstring Details;
        FILETIME Local;
        UINT NameId;

        if (!m_Filters[Event.Source])
            continue;

        if (FileTimeToLocalFileTime((const FILETIME*)&Event.Time, &Local))
            FileTimeToSystemTime(&Local, &Time);
        Details = DescribeEvent(Entry, &NameId);

        /* The buffers of the processors are not in order, so sort by the time */
        Row.Key = Entry.Number;
        Row.Cells.push_back(NumberCell(Print(L"%02u:%02u:%02u.%03u", Time.wHour, Time.wMinute,
                                             Time.wSecond, Time.wMilliseconds),
                                       (double)Event.Time.QuadPart));
        if (Event.Processor == UNKNOWN_PROCESSOR)
            Row.Cells.push_back(NumberCell(L"-", -1));
        else
            Row.Cells.push_back(CountCell(Event.Processor));
        Row.Cells.push_back(TextCell(GetText(NameId)));
        Row.Cells.push_back(TextCell(Entry.ProcessName));
        Row.Cells.push_back(CountCell(Event.ProcessId));
        Row.Cells.push_back(TextCell(Details));
        Rows.push_back(Row);
    }
    m_EventList->SetRows(Rows);
}

static
UINT
GetPriorityName(
    _In_ ULONG PriorityClass)
{
    switch (PriorityClass)
    {
        case REALTIME_PRIORITY_CLASS:
            return IDS_PRIORITY_REALTIME;
        case HIGH_PRIORITY_CLASS:
            return IDS_PRIORITY_HIGH;
        case ABOVE_NORMAL_PRIORITY_CLASS:
            return IDS_PRIORITY_ABOVE;
        case NORMAL_PRIORITY_CLASS:
            return IDS_PRIORITY_NORMAL;
        case BELOW_NORMAL_PRIORITY_CLASS:
            return IDS_PRIORITY_BELOW;
        case IDLE_PRIORITY_CLASS:
            return IDS_PRIORITY_LOW;
        default:
            return 0;
    }
}

/** Names the priority of a process that can't be opened by its base priority. */
static
UINT
GetBasePriorityName(
    _In_ LONG BasePriority)
{
    if (BasePriority >= 16)
        return IDS_PRIORITY_REALTIME;
    if (BasePriority >= 11)
        return IDS_PRIORITY_HIGH;
    if (BasePriority >= 9)
        return IDS_PRIORITY_ABOVE;
    if (BasePriority >= 7)
        return IDS_PRIORITY_NORMAL;
    if (BasePriority >= 5)
        return IDS_PRIORITY_BELOW;
    return IDS_PRIORITY_LOW;
}

void
TaskApp::RefreshDetails()
{
    std::map<ULONG, PROCESS_STATE>::iterator Item;
    std::vector<LIST_ROW> Rows;

    for (Item = m_Sampler.Processes.begin(); Item != m_Sampler.Processes.end(); ++Item)
    {
        const PROCESS_STATE& Process = Item->second;
        std::map<ULONG, HWND>::iterator Window = m_Windows.find(Item->first);
        BOOL IsHung = (Window != m_Windows.end()) && IsHungAppWindow(Window->second);
        UINT PriorityId = GetPriorityName(Process.PriorityClass);
        LIST_ROW Row = LIST_ROW();

        if (!PriorityId)
            PriorityId = GetBasePriorityName(Process.BasePriority);
        Row.Key = ProcessKey(Process);
        Row.Cells.push_back(TextCell(Process.Name));
        Row.Cells.push_back(CountCell(Process.ProcessId));
        Row.Cells.push_back(TextCell(GetText(IsHung ? IDS_NOT_RESPONDING : IDS_RUNNING)));
        Row.Cells.push_back(TextCell(Process.User));
        Row.Cells.push_back(CountCell(Process.SessionId));
        Row.Cells.push_back(NumberCell(Print(L"%02.0f", Process.Cpu), Process.Cpu));
        Row.Cells.push_back(NumberCell(FormatDuration(Process.CpuTime / 10000000, FALSE),
                                       (double)Process.CpuTime));
        Row.Cells.push_back(NumberCell(Print(L"%.0f K", Process.WorkingSet / KB),
                                       (double)Process.WorkingSet));
        Row.Cells.push_back(CountCell(Process.Threads));
        Row.Cells.push_back(CountCell(Process.Handles));
        Row.Cells.push_back(TextCell(GetText(PriorityId)));
        Row.Cells.push_back(TextCell(FormatMask(Process.Affinity)));
        Rows.push_back(Row);
    }
    m_DetailsList->SetRows(Rows);
}

/* Reads all Win32 services */
static
void
QueryServices(
    _Out_ std::vector<SERVICE_ENTRY>& Services)
{
    std::vector<UCHAR> Buffer(0x10000);
    DWORD Needed = 0, Count = 0, Resume = 0;
    LPENUM_SERVICE_STATUS_PROCESSW Entries;
    SC_HANDLE Manager;
    BOOL IsDone;

    Services.clear();
    Manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT | SC_MANAGER_ENUMERATE_SERVICE);
    if (!Manager)
        return;

    do
    {
        IsDone = EnumServicesStatusExW(Manager, SC_ENUM_PROCESS_INFO, SERVICE_WIN32,
                                       SERVICE_STATE_ALL, &Buffer[0], (DWORD)Buffer.size(),
                                       &Needed, &Count, &Resume, NULL);
        if (!IsDone && GetLastError() != ERROR_MORE_DATA)
            break;

        Entries = (LPENUM_SERVICE_STATUS_PROCESSW)&Buffer[0];
        for (DWORD i = 0; i < Count; i++)
        {
            SERVICE_ENTRY Entry;

            Entry.Name = Entries[i].lpServiceName;
            Entry.DisplayName = Entries[i].lpDisplayName;
            Entry.ProcessId = Entries[i].ServiceStatusProcess.dwProcessId;
            Entry.State = Entries[i].ServiceStatusProcess.dwCurrentState;
            Services.push_back(Entry);
        }
        if (!IsDone && !Count)
            Buffer.resize(Buffer.size() + Needed);
    } while (!IsDone);
    CloseServiceHandle(Manager);
}

static
UINT
GetServiceStateName(
    _In_ ULONG State)
{
    switch (State)
    {
        case SERVICE_RUNNING:
            return IDS_RUNNING;
        case SERVICE_START_PENDING:
        case SERVICE_CONTINUE_PENDING:
            return IDS_STARTING;
        case SERVICE_STOP_PENDING:
            return IDS_STOPPING;
        case SERVICE_PAUSED:
        case SERVICE_PAUSE_PENDING:
            return IDS_PAUSED;
        default:
            return IDS_STOPPED;
    }
}

void
TaskApp::RefreshServices()
{
    std::vector<LIST_ROW> Rows;

    if (m_ServiceAge-- > 0)
        return;
    m_ServiceAge = SERVICE_INTERVAL;

    QueryServices(m_Services);
    for (size_t i = 0; i < m_Services.size(); i++)
    {
        const SERVICE_ENTRY& Service = m_Services[i];
        LIST_ROW Row = LIST_ROW();

        /* FNV of the name, the order can change */
        Row.Key = 14695981039346656037ULL;
        for (size_t Letter = 0; Letter < Service.Name.size(); Letter++)
            Row.Key = (Row.Key ^ Service.Name[Letter]) * 1099511628211ULL;

        Row.Cells.push_back(TextCell(Service.Name));
        Row.Cells.push_back(NumberCell(Service.ProcessId ? Print(L"%lu", Service.ProcessId) : L"",
                                       Service.ProcessId));
        Row.Cells.push_back(TextCell(Service.DisplayName));
        Row.Cells.push_back(TextCell(GetText(GetServiceStateName(Service.State))));
        Rows.push_back(Row);
    }
    m_ServiceList->SetRows(Rows);
}

/* ACTIONS ********************************************************************/

TaskList*
TaskApp::GetActiveList()
{
    if (m_IsCompact)
        return m_CompactList;

    switch (m_Page)
    {
        case ProcessesPage:
            return m_ProcessList;
        case PerformancePage:
            return (m_Tile == ProcessorsTile) ? m_CpuList : NULL;
        case HistoryPage:
            return m_HistoryList;
        case EventsPage:
            return m_EventList;
        case DetailsPage:
            return m_DetailsList;
        default:
            return m_ServiceList;
    }
}

PPROCESS_STATE
TaskApp::GetSelectedProcess()
{
    TaskList* List = GetActiveList();
    PPROCESS_STATE Process;
    ULONG64 Key;

    if (List != m_CompactList && List != m_ProcessList && List != m_DetailsList)
        return NULL;
    if (!List->GetSelection(&Key))
        return NULL;

    Process = m_Sampler.FindProcess((ULONG)Key);
    return (Process && ProcessKey(*Process) == Key) ? Process : NULL;
}

void
TaskApp::Fail(
    _In_ DWORD Error)
{
    WCHAR Reason[512] = L"";

    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, Error, 0,
                   Reason, _countof(Reason), NULL);
    MessageBoxW(m_Window, PrintId(IDS_FAILED, Reason).c_str(), GetText(IDS_TITLE).c_str(),
                MB_ICONERROR);
}

/** Opens a process, but not another one that got the same id since the last sample. */
HANDLE
TaskApp::OpenChecked(
    _In_ const PROCESS_STATE& Process,
    _In_ DWORD Access)
{
    FILETIME Created, Exited, Kernel, User;
    ULARGE_INTEGER Time;
    HANDLE Handle;

    Handle = OpenProcess(Access | PROCESS_QUERY_INFORMATION, FALSE, Process.ProcessId);
    if (!Handle)
        return NULL;

    if (GetProcessTimes(Handle, &Created, &Exited, &Kernel, &User))
    {
        Time.LowPart = Created.dwLowDateTime;
        Time.HighPart = Created.dwHighDateTime;
        if (Time.QuadPart == (ULONG64)Process.CreateTime)
            return Handle;
    }
    CloseHandle(Handle);
    SetLastError(ERROR_INVALID_PARAMETER);
    return NULL;
}

/** Asks an app to close first. A second request, or a hung app, ends it for good. */
void
TaskApp::EndTask(
    _In_ BOOL IsForced)
{
    PPROCESS_STATE Selected = GetSelectedProcess();
    std::map<ULONG, HWND>::iterator Window;
    PROCESS_STATE Process;
    BOOL IsCritical;
    HANDLE Handle;
    ULONG64 Key;

    if (!Selected || Selected->ProcessId <= 4)
        return;

    /* A message box lets samples run, which can remove the entry */
    Process = *Selected;
    Key = ProcessKey(Process);
    Window = m_Windows.find(Process.ProcessId);
    if (!IsForced && Window != m_Windows.end() && !IsHungAppWindow(Window->second) &&
        m_Closing.find(Key) == m_Closing.end())
    {
        m_Closing[Key] = Key;
        PostMessageW(Window->second, WM_CLOSE, 0, 0);
        return;
    }
    m_Closing.erase(Key);

    Handle = OpenChecked(Process, PROCESS_TERMINATE);
    if (!Handle)
    {
        Fail(GetLastError());
        return;
    }

    IsCritical = IsCriticalProcess(Handle);
    if ((!IsCritical && !IsForced) ||
        MessageBoxW(m_Window,
                    PrintId(IsCritical ? IDS_END_CRITICAL : IDS_END_CONFIRM,
                            Process.Name.c_str()).c_str(),
                    GetText(IDS_TITLE).c_str(),
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES)
    {
        if (!TerminateProcess(Handle, 1))
            Fail(GetLastError());
    }
    CloseHandle(Handle);
}

void
TaskApp::SetPriority(
    _In_ UINT Command)
{
    static const DWORD Classes[] =
    {
        REALTIME_PRIORITY_CLASS, HIGH_PRIORITY_CLASS, ABOVE_NORMAL_PRIORITY_CLASS,
        NORMAL_PRIORITY_CLASS, BELOW_NORMAL_PRIORITY_CLASS, IDLE_PRIORITY_CLASS
    };
    PPROCESS_STATE Selected = GetSelectedProcess();
    PROCESS_STATE Process;
    HANDLE Handle;

    if (!Selected)
        return;

    Process = *Selected;
    if (Command == IDM_REALTIME &&
        MessageBoxW(m_Window, GetText(IDS_REALTIME_CONFIRM).c_str(), GetText(IDS_TITLE).c_str(),
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
    {
        return;
    }

    Handle = OpenChecked(Process, PROCESS_SET_INFORMATION);
    if (!Handle || !SetPriorityClass(Handle, Classes[Command - IDM_REALTIME]))
        Fail(GetLastError());
    if (Handle)
        CloseHandle(Handle);
}

void
TaskApp::OpenAffinity()
{
    PPROCESS_STATE Process = GetSelectedProcess();
    ULONG_PTR ProcessMask, SystemMask;
    HANDLE Handle;

    if (!Process)
        return;

    Handle = OpenChecked(*Process, 0);
    if (!Handle || !GetProcessAffinityMask(Handle, &ProcessMask, &SystemMask))
    {
        Fail(GetLastError());
        if (Handle)
            CloseHandle(Handle);
        return;
    }
    CloseHandle(Handle);

    m_AffinityTarget = *Process;
    m_Picker->SetProcessors(&m_Sampler.Cpus, SystemMask, ProcessMask);
    SetText(L"AffinityTitle", PrintId(IDS_AFFINITY_TITLE, Process->Name.c_str()));
    Show(L"MainLayer", false);
    Show(L"AffinityLayer", true);
    m_Picker->SetKeyFocus();
}

void
TaskApp::CloseAffinity(
    _In_ BOOL IsApplied)
{
    HANDLE Handle;

    if (IsApplied)
    {
        if (!m_Picker->GetSelected())
        {
            MessageBoxW(m_Window, GetText(IDS_AFFINITY_NONE).c_str(), GetText(IDS_TITLE).c_str(),
                        MB_ICONINFORMATION);
            return;
        }

        Handle = OpenChecked(m_AffinityTarget, PROCESS_SET_INFORMATION);
        if (!Handle || !SetProcessAffinityMask(Handle, m_Picker->GetSelected()))
            Fail(GetLastError());
        if (Handle)
            CloseHandle(Handle);
    }
    Show(L"AffinityLayer", false);
    Show(L"MainLayer", true);
}

void
TaskApp::OpenLocation()
{
    PPROCESS_STATE Process = GetSelectedProcess();

    if (!Process || Process->Path.empty())
        return;
    ShellExecuteW(m_Window, NULL, L"explorer.exe", (L"/select,\"" + Process->Path + L"\"").c_str(),
                  NULL, SW_SHOWNORMAL);
}

void
TaskApp::ControlSelectedService(
    _In_ BOOL IsStart)
{
    SC_HANDLE Manager, Service = NULL;
    SERVICE_STATUS Status;
    std::wstring Name;
    BOOL IsDone = FALSE;
    DWORD Error;
    ULONG64 Key;

    if (!m_ServiceList->GetSelection(&Key))
        return;
    for (size_t i = 0; i < m_Services.size(); i++)
    {
        ULONG64 Hash = 14695981039346656037ULL;

        for (size_t Letter = 0; Letter < m_Services[i].Name.size(); Letter++)
            Hash = (Hash ^ m_Services[i].Name[Letter]) * 1099511628211ULL;
        if (Hash == Key)
            Name = m_Services[i].Name;
    }

    Manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (Manager)
        Service = OpenServiceW(Manager, Name.c_str(), IsStart ? SERVICE_START : SERVICE_STOP);
    if (Service)
        IsDone = IsStart ? StartServiceW(Service, 0, NULL) :
                           ControlService(Service, SERVICE_CONTROL_STOP, &Status);
    Error = GetLastError();
    if (Service)
        CloseServiceHandle(Service);
    if (Manager)
        CloseServiceHandle(Manager);

    if (!IsDone)
        Fail(Error);
    m_ServiceAge = 0;
    RefreshServices();
}

void
TaskApp::RunTask()
{
    HMODULE Shell = GetModuleHandleW(L"shell32.dll");
    PRUN_DIALOG RunDialog;

    RunDialog = (PRUN_DIALOG)(PVOID)GetProcAddress(Shell, (LPCSTR)RUN_DIALOG_ORDINAL);
    if (RunDialog)
    {
        RunDialog(m_Window, LoadIconW(m_Instance, MAKEINTRESOURCEW(IDI_TASKMGR)), NULL,
                  GetText(IDS_RUN_TITLE).c_str(), GetText(IDS_RUN_TEXT).c_str(),
                  RUN_CALC_DIRECTORY);
    }
}

void
TaskApp::OnCommand(
    _In_ UINT Command)
{
    switch (Command)
    {
        case IDM_RUN:
            RunTask();
            break;

        case IDM_EXIT:
            PostMessageW(m_Window, WM_CLOSE, 0, 0);
            break;

        case IDM_ONTOP:
            m_IsOnTop = !m_IsOnTop;
            CheckMenuItem(m_Menu, IDM_ONTOP, m_IsOnTop ? MF_CHECKED : MF_UNCHECKED);
            SetWindowPos(m_Window, m_IsOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE);
            break;

        case IDM_REFRESH:
            m_ServiceAge = 0;
            Sample();
            break;

        case IDM_SPEED_HIGH:
        case IDM_SPEED_NORMAL:
        case IDM_SPEED_LOW:
        case IDM_SPEED_PAUSED:
            SetSpeed(Command);
            break;

        case IDM_END:
            EndTask(FALSE);
            break;

        case IDM_KILL:
            EndTask(TRUE);
            break;

        case IDM_AFFINITY:
            OpenAffinity();
            break;

        case IDM_LOCATION:
            OpenLocation();
            break;

        case IDM_GO_DETAILS:
        {
            PPROCESS_STATE Process = GetSelectedProcess();
            ULONG64 Key;

            if (!Process)
                break;
            Key = ProcessKey(*Process);
            if (m_IsCompact)
                SetCompact(FALSE);
            ShowPage(DetailsPage);
            m_DetailsList->Select(Key);
            break;
        }

        case IDM_REALTIME:
        case IDM_HIGH:
        case IDM_ABOVE:
        case IDM_NORMAL:
        case IDM_BELOW:
        case IDM_LOW:
            SetPriority(Command);
            break;

        case IDM_GRAPH_OVERALL:
        case IDM_GRAPH_LOGICAL:
        case IDM_GRAPH_NODES:
            m_CpuView = (CPU_VIEW)(Command - IDM_GRAPH_OVERALL);
            CheckGraphItems();
            RefreshPerformance();
            break;

        case IDM_GRAPH_KERNEL:
            m_ShowKernel = !m_ShowKernel;
            CheckGraphItems();
            RefreshPerformance();
            break;

        case IDM_SERVICE_START:
        case IDM_SERVICE_STOP:
            ControlSelectedService(Command == IDM_SERVICE_START);
            break;
    }
}

UINT
TaskApp::TrackMenu(
    _In_ int Index,
    _In_ POINT Point)
{
    return TrackPopupMenu(GetSubMenu(m_Popups, Index), TPM_RETURNCMD | TPM_RIGHTBUTTON, Point.x,
                          Point.y, 0, m_Window, NULL);
}

void
TaskApp::OnListSelect(
    _In_ TaskList* List)
{
    UpdateCommands();
}

void
TaskApp::OnListMenu(
    _In_ TaskList* List,
    _In_ POINT Point)
{
    ClientToScreen(m_Root->GetHWND(), &Point);

    if (List == m_ServiceList)
    {
        OnCommand(TrackMenu(2, Point));
        return;
    }

    PPROCESS_STATE Process = GetSelectedProcess();
    UINT State = (Process && Process->ProcessId > 4) ? MF_ENABLED : MF_GRAYED;
    HMENU Menu = GetSubMenu(m_Popups, 0);
    HANDLE Handle;
    DWORD Class = 0;

    if (!Process)
        return;

    Handle = OpenChecked(*Process, 0);
    if (Handle)
    {
        Class = GetPriorityClass(Handle);
        CloseHandle(Handle);
    }
    for (UINT i = 0; i <= IDM_LOW - IDM_REALTIME; i++)
    {
        BOOL IsCurrent = (GetPriorityName(Class) == IDS_PRIORITY_REALTIME + i);

        CheckMenuItem(Menu, IDM_REALTIME + i, IsCurrent ? MF_CHECKED : MF_UNCHECKED);
        EnableMenuItem(Menu, IDM_REALTIME + i, State);
    }
    EnableMenuItem(Menu, IDM_END, State);
    EnableMenuItem(Menu, IDM_KILL, State);
    EnableMenuItem(Menu, IDM_AFFINITY, State);
    EnableMenuItem(Menu, IDM_LOCATION, Process->Path.empty() ? MF_GRAYED : MF_ENABLED);
    EnableMenuItem(Menu, IDM_GO_DETAILS, (List == m_DetailsList) ? MF_GRAYED : MF_ENABLED);
    OnCommand(TrackMenu(0, Point));
}

void
TaskApp::OnListDelete(
    _In_ TaskList* List)
{
    if (List != m_ServiceList)
        EndTask(List == m_DetailsList);
}

void
TaskApp::OnRightClick(
    _In_ Element* Target)
{
    POINT Point;

    if (Target != m_Graph || m_Tile != CpuTile)
        return;

    GetCursorPos(&Point);
    OnCommand(TrackMenu(1, Point));
}

void
TaskApp::OnClick(
    _In_ Element* Target)
{
    ATOM Id = Target->GetID();

    for (int i = 0; i < PageCount; i++)
    {
        if (Id == StrToID(Print(L"Tab%d", i).c_str()))
        {
            ShowPage(i);
            return;
        }
    }
    for (int i = 0; i < TILE_COUNT; i++)
    {
        if (Target == m_Tiles[i])
        {
            ShowTile(i);
            return;
        }
    }
    for (int i = 0; i < FILTER_COUNT; i++)
    {
        if (Id == StrToID(Print(L"Filter%d", i).c_str()))
        {
            m_Filters[i] = !m_Filters[i];
            Target->SetSelected(m_Filters[i] != FALSE);
            m_IsLogChanged = TRUE;
            RefreshEvents();
            return;
        }
    }

    if (Id == StrToID(L"ToggleDetails"))
    {
        SetCompact(!m_IsCompact);
    }
    else if (Id == StrToID(L"EndTask"))
    {
        EndTask(m_Page == DetailsPage && !m_IsCompact);
    }
    else if (Id == StrToID(L"PauseEvents"))
    {
        m_IsLogPaused = !m_IsLogPaused;
        Target->SetSelected(m_IsLogPaused != FALSE);
    }
    else if (Id == StrToID(L"ClearEvents"))
    {
        m_Log.clear();
        m_IsLogChanged = TRUE;
        RefreshEvents();
    }
    else if (Id == StrToID(L"AffinityAll"))
    {
        m_Picker->SelectAll();
    }
    else if (Id == StrToID(L"AffinityOk") || Id == StrToID(L"AffinityCancel"))
    {
        CloseAffinity(Id == StrToID(L"AffinityOk"));
    }
}

/* ENTRY **********************************************************************/

int
WINAPI
wWinMain(
    _In_ HINSTANCE Instance,
    _In_opt_ HINSTANCE Previous,
    _In_ PWSTR CommandLine,
    _In_ int ShowCommand)
{
    HWND Running = FindWindowW(WINDOW_CLASS, NULL);
    HRESULT hr;

    if (Running)
    {
        ::ShowWindow(Running, SW_RESTORE);
        SetForegroundWindow(Running);
        return 0;
    }

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    SetProcessDPIAware();
    EnablePrivilege(SE_DEBUG_NAME);
    EnablePrivilege(SE_INC_BASE_PRIORITY_NAME);
    EnablePrivilege(SE_SYSTEM_PROFILE_NAME);

    hr = InitProcessPriv(ROSUI_VERSION_WIN10_2022, NULL, FALSE, FALSE);
    if (SUCCEEDED(hr))
        hr = InitThread(NULL);
    if (SUCCEEDED(hr))
        hr = RegisterAllControls();
    if (SUCCEEDED(hr))
        hr = TaskList::Register(Instance);
    if (SUCCEEDED(hr))
        hr = TaskGraph::Register(Instance);
    if (SUCCEEDED(hr))
        hr = TaskTile::Register(Instance);
    if (SUCCEEDED(hr))
        hr = ProcessorPicker::Register(Instance);
    if (SUCCEEDED(hr) && !CreateTaskFonts())
        hr = E_OUTOFMEMORY;

    if (SUCCEEDED(hr))
    {
        App = new TaskApp();
        hr = App->Start(Instance, ShowCommand);
        if (SUCCEEDED(hr))
            StartMessagePump();
        App->Finish();
    }

    if (FAILED(hr))
    {
        MessageBoxW(NULL, Print(L"0x%08lx", hr).c_str(), GetText(IDS_TITLE).c_str(),
                    MB_ICONERROR);
    }
    DeleteTaskFonts();
    CoUninitialize();
    return FAILED(hr);
}

/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Folder pane preferences and splitter windows
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shlwapi_undoc.h>
#include <atlbase.h>
#include <atlcom.h>
#include "objects.h"

static const WCHAR PaneKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Modules\\GlobalSettings\\Sizer";

int
CFolderFrame::ReadPreference(
    _In_ PCWSTR Name,
    _In_ int Default)
{
    int Value;
    if (m_Settings)
        return SUCCEEDED(SHPropertyBag_ReadInt(m_Settings, Name, &Value)) ? Value : Default;

    DWORD Size = sizeof(Value);
    if (SHRegGetValueW(HKEY_CURRENT_USER, PaneKey, Name, SRRF_RT_REG_DWORD, NULL, &Value, &Size) ||
        Size != sizeof(Value))
        return Default;
    return Value;
}

void
CFolderFrame::WritePreference(
    _In_ PCWSTR Name,
    _In_ int Value)
{
    if (m_Settings)
        SHPropertyBag_WriteInt(m_Settings, Name, Value);
    else if (!SHRestricted(REST_NOSAVESET))
        SHSetValueW(HKEY_CURRENT_USER, PaneKey, Name, REG_DWORD, &Value, sizeof(Value));
}

void CFolderFrame::LoadPanes()
{
    m_Settings.Release();
    IUnknown_QueryService(m_Host, SID_ExplorerPaneVisibility, IID_IPropertyBag,
                          reinterpret_cast<void **>(&m_Settings));

    FramePane *Panes[] = { &m_Details, &m_Preview };
    for (FramePane *Pane : Panes)
    {
        Pane->Saved = ReadPreference(Pane->VisibleKey, -1);
        Pane->Modified = false;
        Pane->Size = ReadPreference(Pane->SizeKey, 0);
    }
}

void
FramePane::Resolve(
    _In_ EXPLORERPANESTATE Policy,
    _In_ bool Default)
{
    int State = Policy & EPS_STATE_MASK;
    Visible = State == EPS_DONTCARE ? Default : State == EPS_DEFAULT_ON;
    Enabled = !(Policy & EPS_FORCE);
    if (Enabled && (Modified || !(Policy & EPS_INITIALSTATE)) && (Saved == 0 || Saved == 1))
        Visible = Saved != 0;
}

FramePane *
CFolderFrame::FindPane(
    _In_ DWORD Command)
{
    if (Command == FRAMECMD_DETAILS)
        return &m_Details;
    if (Command == FRAMECMD_PREVIEW)
        return &m_Preview;
    return NULL;
}

STDMETHODIMP
CFolderFrame::QueryStatus(
    _In_opt_ const GUID *Group,
    _In_ ULONG Count,
    _Inout_updates_(Count) OLECMD *Commands,
    _Inout_opt_ OLECMDTEXT *Text)
{
    if (!Group || *Group != IID_IViewFrame)
        return OLECMDERR_E_UNKNOWNGROUP;
    if (!Commands)
        return E_POINTER;

    for (ULONG Index = 0; Index < Count; ++Index)
    {
        FramePane *Pane = FindPane(Commands[Index].cmdID);
        Commands[Index].cmdf = 0;
        if (!Pane)
            continue;
        Commands[Index].cmdf = OLECMDF_SUPPORTED;
        if (Pane->Enabled)
            Commands[Index].cmdf |= OLECMDF_ENABLED;
        if (Pane->Visible)
            Commands[Index].cmdf |= OLECMDF_LATCHED;
    }
    return S_OK;
}

STDMETHODIMP
CFolderFrame::Exec(
    _In_opt_ const GUID *Group,
    _In_ DWORD Command,
    _In_ DWORD Options,
    _In_opt_ VARIANT *Input,
    _Out_opt_ VARIANT *Output)
{
    if (!Group || *Group != IID_IViewFrame)
        return OLECMDERR_E_UNKNOWNGROUP;
    FramePane *Pane = FindPane(Command);
    if (!Pane)
        return OLECMDERR_E_NOTSUPPORTED;
    if (!Pane->Enabled || !m_Content || m_Changing)
        return OLECMDERR_E_DISABLED;

    m_Changing = true;
    Pane->Saved = !Pane->Visible;
    Pane->Modified = true;
    WritePreference(Pane->VisibleKey, Pane->Saved);
    UpdatePanes();
    m_Changing = false;
    return S_OK;
}

int
FramePane::Extent(
    _In_ int Available,
    _In_ int Default) const
{
    int Requested = Size > 0 ? Size : Default;
    return min(max(Requested, 48), max(Available - 64, 0));
}

void
CFolderFrame::PositionGrip(
    _Inout_ FramePane &Pane,
    _In_ const RECT &Bounds)
{
    if (!Pane.Visible)
    {
        if (Pane.Grip)
            ShowWindow(Pane.Grip, SW_HIDE);
        return;
    }

    if (!Pane.Grip)
    {
        WNDCLASSW Class = {};
        Class.lpfnWndProc = GripProc;
        Class.hInstance = _AtlBaseModule.GetModuleInstance();
        Class.hbrBackground = GetSysColorBrush(COLOR_3DFACE);
        Class.lpszClassName = L"FolderPaneSplitter";
        if (!RegisterClassW(&Class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            return;

        Pane.Grip = CreateWindowExW(0, Class.lpszClassName, NULL, WS_CHILD | WS_CLIPSIBLINGS,
                                    0, 0, 0, 0, m_Window, NULL, Class.hInstance, NULL);
        if (!Pane.Grip)
            return;
    }

    RECT Client;
    GetClientRect(m_Window, &Client);
    bool Vertical = &Pane == &m_Preview;
    SetWindowPos(Pane.Grip, HWND_TOP, Vertical ? Bounds.right : 0, Vertical ? 0 : Bounds.bottom,
                 Vertical ? 4 : Client.right, Vertical ? Bounds.bottom : 4,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

LRESULT
CALLBACK
CFolderFrame::GripProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    HWND Parent = GetParent(Window);
    CFolderFrame *Frame = reinterpret_cast<CFolderFrame *>(GetWindowLongPtrW(Parent, GWLP_USERDATA));
    if (!Frame)
        return DefWindowProcW(Window, Message, WParam, LParam);

    bool Vertical = Window == Frame->m_Preview.Grip;
    FramePane &Pane = Vertical ? Frame->m_Preview : Frame->m_Details;
    switch (Message)
    {
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(NULL, Vertical ? IDC_SIZEWE : IDC_SIZENS));
            return TRUE;

        case WM_LBUTTONDOWN:
            SetCapture(Window);
            return 0;

        case WM_MOUSEMOVE:
        case WM_LBUTTONUP:
            if (GetCapture() == Window)
            {
                POINT Point = { (SHORT)LOWORD(LParam), (SHORT)HIWORD(LParam) };
                MapWindowPoints(Window, Parent, &Point, 1);
                RECT Client;
                GetClientRect(Parent, &Client);
                int Available = Vertical ? Client.right : Client.bottom;
                int Previous = Pane.Size;
                Pane.Size = max(48, Available - (Vertical ? Point.x : Point.y));
                Pane.Size = Pane.Extent(Available, 48);
                if (Previous != Pane.Size)
                    Frame->Resize();
                if (Message == WM_LBUTTONUP)
                {
                    ReleaseCapture();
                    Frame->WritePreference(Pane.SizeKey, Pane.Size);
                }
            }
            return 0;
    }
    return DefWindowProcW(Window, Message, WParam, LParam);
}

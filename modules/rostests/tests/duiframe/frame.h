/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Shared interface for the folder view and DirectUI pane
 */

#pragma once

#define WM_UPDATE_SELECTION (WM_APP + 1)
#define WM_OPEN_FOLDER      (WM_APP + 2)
#define WM_INSPECT_ELEMENT  (WM_APP + 3)

struct DETAILS
{
    WCHAR Title[MAX_PATH];
    WCHAR Type[128];
    WCHAR Location[MAX_PATH];
    WCHAR Selection[64];
    WCHAR Size[80];
    WCHAR Modified[100];
    DWORD Count;
    ULONGLONG Bytes;
};

void
LogEvent(
    _In_z_ PCWSTR Format, ...);

HRESULT StartDirectUI();
void StopDirectUI();

HRESULT
LoadPane(
    _In_ HWND Parent,
    _In_ HWND Tree,
    _In_opt_ PCWSTR File,
    _In_ PCWSTR Resource);

void ClosePane();

void
SetPaneBounds(
    _In_ const RECT *Bounds);

void
ShowDetails(
    _In_ const DETAILS *Details);

void
InspectElement(
    _In_ HWND Properties);

BOOL
CheckPane(
    _In_ const DETAILS *Details);

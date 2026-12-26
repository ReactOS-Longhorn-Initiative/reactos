/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Shared interface for the folder view and DirectUI pane
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#define WM_UPDATE_SELECTION (WM_APP + 1)
#define WM_OPEN_FOLDER      (WM_APP + 2)
#define WM_INSPECT_ELEMENT  (WM_APP + 3)

struct IFrameWorkItem;

BOOL
TestPreviewInitializers(
    _In_ PCWSTR Path);

BOOL
TestThumbnailProviders(
    _In_ IFrameWorkItem *Work);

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

HRESULT
ReadXmlFile(
    _In_ PCWSTR Path,
    _Outptr_ PWSTR *Markup);

HRESULT
LoadPane(
    _In_ HWND Parent,
    _In_ HWND Tree,
    _In_opt_ PCWSTR File,
    _In_ PCWSTR Resource);

void ClosePane();

BOOL
InspectPreview(
    _In_ HWND FrameWindow);

BOOL
CheckPreviewBounds(
    _In_ HWND FrameWindow,
    _In_ HWND View,
    _In_ BOOL Photo);

BOOL
CheckEditorBounds(
    _In_ HWND Dialog);

BOOL
CheckPreviewSelection(
    _In_ const DETAILS *Data,
    _In_ BOOL Photo,
    _In_opt_ const SIZE *Original = NULL);

BOOL
CheckPendingPreview(
    _In_ PCWSTR Expected);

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

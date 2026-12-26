/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Selection details and thumbnails in folder layouts
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

class CDetailsEditor;
struct IShellView;
struct IFrameTaskManager;

EXTERN_C const GUID DECLSPEC_SELECTANY PreviewTaskId =
    { 0x82960f41, 0x6696, 0x44fa, { 0xb5, 0x67, 0xe3, 0x89, 0xeb, 0x8f, 0xdf, 0x73 } };

inline DirectUI::Element *
FindLayoutElement(
    _In_ DirectUI::Element *Root,
    _In_ PCWSTR Name)
{
    ATOM Id = StrToID(Name);
    return Id ? Root->FindDescendent(Id) : NULL;
}

void
UpdateFolderPreview(
    _In_ DirectUI::Element *Pane,
    _In_opt_ IShellView *View,
    _In_ HWND Window,
    _In_ IFrameTaskManager *Tasks,
    _In_ CDetailsEditor *Editor);

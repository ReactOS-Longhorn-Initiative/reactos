/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     File preview pane lifetime and selection updates
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

class CFrameTasks;
class CPreviewRequest;

EXTERN_C const GUID DECLSPEC_SELECTANY FilePreviewTaskId =
    { 0xfdcc73e4, 0x54fe, 0x447f, { 0xbc, 0x65, 0xc7, 0x98, 0x2f, 0x14, 0xb1, 0x39 } };

HRESULT
InitializeFilePreview(
    _In_ IUnknown *Handler,
    _In_ IShellItem *Item);

class CFilePreview
{
    HWND m_Window = NULL;
    CPreviewRequest *m_Request = NULL;

public:
    ~CFilePreview();
    void Clear();
    void SetVisible(_In_ HWND Parent, _In_ bool Visible);
    void Update(_In_opt_ IShellView *View, _In_ CFrameTasks *Tasks);
    void Arrange(_In_ const RECT *Bounds);
    bool OwnsInput(_In_ HWND Window) const;
    bool Translate(_Inout_ MSG *Message);
};

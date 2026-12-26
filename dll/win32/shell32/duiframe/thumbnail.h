/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Thumbnail providers for shell view previews
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

struct IFrameWorkItem;

HBITMAP
ReadPreviewBitmap(
    _In_ IShellItem *Item,
    _In_ UINT Edge,
    _In_ IFrameWorkItem *Work,
    _Out_ SIZE *Dimensions);

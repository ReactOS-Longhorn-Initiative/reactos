/*
 * PROJECT:     ReactOS Advapi32
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Access to the WMI device, shared with event tracing
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

ULONG
GetWmiDevice(
    _Out_ PHANDLE Device);

ULONG
OpenDataBlock(
    _In_ ULONG IoControlCode,
    _In_ const GUID *Guid,
    _In_ ULONG DesiredAccess,
    _Out_ HANDLE *DataBlockHandle);

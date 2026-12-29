/*
 * PROJECT:     ReactOS NT User-Mode Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Event tracing, private definitions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <ntdll.h>
#include <winioctl.h>
#include <wmistr.h>
#include <evntrace.h>
#include <wmiioctl.h>
#include <wmitrace.h>

/* The number of sessions that the kernel can run */
#define TRACE_MAX_SESSIONS 64

ULONG
NTAPI
TraceSetError(
    _In_ ULONG Error);

NTSTATUS
NTAPI
TraceOpenDevice(
    _Out_ PHANDLE Device);

NTSTATUS
NTAPI
TraceSendRequest(
    _In_ ULONG IoControlCode,
    _In_reads_bytes_(InputSize) PVOID Input,
    _In_ ULONG InputSize,
    _Out_writes_bytes_(OutputSize) PVOID Output,
    _In_ ULONG OutputSize,
    _Out_opt_ PULONG ReturnSize);

/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     What the rest of the kernel tells event trace sessions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

/* The routine in ntdll that waits for the messages to event providers, optional */
extern PVOID WmipMessageThreadRoutine;

VOID
NTAPI
WmiReportProcess(
    _In_ PEPROCESS Process,
    _In_ BOOLEAN IsCreated);

VOID
NTAPI
WmiReportThread(
    _In_ PETHREAD Thread,
    _In_opt_ PINITIAL_TEB InitialTeb,
    _In_ BOOLEAN IsCreated);

VOID
NTAPI
WmiReportImageUnmap(
    _In_ PEPROCESS Process,
    _In_ PVOID Address);

VOID
NTAPI
WmiReportDriverUnload(
    _In_ PLDR_DATA_TABLE_ENTRY LdrEntry);

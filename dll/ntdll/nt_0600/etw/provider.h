/*
 * PROJECT:     ReactOS NT Layer/System API
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Event providers of Vista, private definitions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "../ntdll_vista.h"

#include <stdio.h>
#include <winreg.h>
#include <wmistr.h>
#include <evntrace.h>
#include <wmitracectl.h>
#include <ndk/cmfuncs.h>
#include <ndk/exfuncs.h>
#include <ndk/obfuncs.h>
#include <ndk/psfuncs.h>
#include <pseh/pseh2.h>

#define TRACE_MAX_PROVIDERS 1024

/* Gets the messages to a provider. The result is the answer if somebody waits for one */
typedef ULONG
(NTAPI *PTRACE_MESSAGE_CALLBACK)(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message,
    _In_opt_ PVOID Context);

typedef struct _TRACE_PROVIDER
{
    GUID Guid;
    ULONG Type;

    /* The upper half of the handle, 0 while nobody uses the entry */
    volatile ULONG Generation;
    ULONG LastGeneration;
    HANDLE KernelHandle;
    PTRACE_MESSAGE_CALLBACK Callback;
    PVOID Context;
    TRACE_ENABLE_INFO Settings;
} TRACE_PROVIDER, *PTRACE_PROVIDER;

/* message.c */

ULONG
NTAPI
EtwDeliverDataBlock(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message);

ULONG
NTAPI
EtwReplyNotification(
    _In_ PWMI_TRACE_MESSAGE_HEADER Message);

VOID
NTAPI
EtwpNotificationThread(
    _In_opt_ PVOID Parameter);

BOOLEAN
NTAPI
TracePrepareMessageThread(VOID);

/* provider.c */

extern RTL_CRITICAL_SECTION TraceProviderLock;
extern PTRACE_PROVIDER TraceProviders[TRACE_MAX_PROVIDERS];

ULONG
NTAPI
TraceFinishCall(
    _In_ ULONG Error);

PTRACE_PROVIDER
NTAPI
TraceFindProvider(
    _In_ REGHANDLE RegHandle);

BOOLEAN
NTAPI
TraceIsEventEnabled(
    _In_ PTRACE_PROVIDER Provider,
    _In_ UCHAR Level,
    _In_ ULONGLONG Keyword);

VOID
NTAPI
TraceApplySettings(
    _Inout_ PTRACE_PROVIDER Provider,
    _Inout_ PWMI_TRACE_ENABLE_MESSAGE Message,
    _In_ BOOLEAN AlwaysNotify);

/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Turns event trace providers on and off
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

/* Kept for as long as a provider is on, even if it isn't registered yet */
typedef struct _WMIP_ENABLED_PROVIDER
{
    LIST_ENTRY ListEntry;
    GUID Guid;

    /* The session, the level and the flags, the way the provider gets them */
    TRACEHANDLE TraceHandle;
} WMIP_ENABLED_PROVIDER, *PWMIP_ENABLED_PROVIDER;

/* Protected by the event control lock */
static LIST_ENTRY EnabledProviderList = { &EnabledProviderList, &EnabledProviderList };

/**
 * @brief Finds out if a provider is on. The caller holds the event control lock.
 */
static
PWMIP_ENABLED_PROVIDER
WmipFindEnabledProvider(
    _In_ LPCGUID Guid)
{
    PWMIP_ENABLED_PROVIDER Provider;
    PLIST_ENTRY Entry;

    for (Entry = EnabledProviderList.Flink;
         Entry != &EnabledProviderList;
         Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_ENABLED_PROVIDER, ListEntry);
        if (IsEqualGUID(&Provider->Guid, Guid))
            return Provider;
    }

    return NULL;
}

/**
 * @brief Gets the handle that a provider writes its events with, or 0 if it is off.
 *
 * The caller holds the event control lock.
 */
TRACEHANDLE
NTAPI
WmipGetProviderTraceHandle(
    _In_ LPCGUID Guid)
{
    PWMIP_ENABLED_PROVIDER Provider = WmipFindEnabledProvider(Guid);

    return Provider ? Provider->TraceHandle : 0;
}

/**
 * @brief Tells everybody who registered this provider, in the kernel and in applications.
 */
static
VOID
WmipNotifyProviders(
    _In_ LPCGUID Guid,
    _In_ TRACEHANDLE TraceHandle,
    _In_ BOOLEAN Enable)
{
    WMI_TRACE_CONTROL_EVENT Event = { { 0 } };

    WmipControlTraceProviders(Guid, TraceHandle, Enable);

    Event.Wnode.BufferSize = sizeof(Event);
    Event.Wnode.Guid = *Guid;
    KeQuerySystemTime(&Event.Wnode.TimeStamp);
    Event.TraceHandle = TraceHandle;
    Event.Enable = Enable;
    WmipSendTraceNode(&Event.Wnode, TRUE);
}

static
NTSTATUS
WmipSwitchProvider(
    _In_ LPCGUID Guid,
    _In_ TRACEHANDLE TraceHandle,
    _In_ BOOLEAN Enable)
{
    PWMIP_ENABLED_PROVIDER Provider = WmipFindEnabledProvider(Guid);

    if (!Enable)
    {
        if (!Provider)
            return STATUS_WMI_GUID_NOT_FOUND;
        if ((USHORT)Provider->TraceHandle != (USHORT)TraceHandle)
            return STATUS_NOT_FOUND;

        RemoveEntryList(&Provider->ListEntry);
        ExFreePoolWithTag(Provider, TAG_WMI_TRACE);
        WmipNotifyProviders(Guid, TraceHandle, FALSE);
        return STATUS_SUCCESS;
    }

    if (!Provider)
    {
        Provider = ExAllocatePoolWithTag(PagedPool, sizeof(*Provider), TAG_WMI_TRACE);
        if (!Provider)
            return STATUS_NO_MEMORY;

        Provider->Guid = *Guid;
        InsertTailList(&EnabledProviderList, &Provider->ListEntry);
    }

    /* A provider only knows one session, so the last one wins */
    Provider->TraceHandle = TraceHandle;
    WmipNotifyProviders(Guid, TraceHandle, TRUE);
    return STATUS_SUCCESS;
}

/**
 * @brief Handles IOCTL_WMI_ENABLE_TRACE_PROVIDER.
 */
NTSTATUS
NTAPI
WmipEnableTraceProvider(
    _In_ PWMI_ENABLE_TRACE_PROVIDER Request,
    _In_ ULONG InputLength,
    _Out_ PULONG OutputLength)
{
    USHORT SessionId = (USHORT)Request->TraceHandle;
    PWMIP_TRACE_SESSION Session;
    NTSTATUS Status;

    *OutputLength = 0;
    if (InputLength < RTL_SIZEOF_THROUGH_FIELD(WMI_ENABLE_TRACE_PROVIDER, Enable))
        return STATUS_UNSUCCESSFUL;

    /* The kernel session has its flags instead of providers */
    if ((SessionId == WMIP_KERNEL_SESSION_ID) || (SessionId == WMI_KERNEL_SESSION_HANDLE))
        return STATUS_ACCESS_DENIED;

    Session = WmipReferenceSession(SessionId);
    if (!Session)
        return STATUS_WMI_INSTANCE_NOT_FOUND;

    Status = WmipCheckTraceAccess(&Request->Guid, TRACELOG_GUID_ENABLE);
    if (NT_SUCCESS(Status))
        Status = WmipCheckTraceAccess(&Session->InstanceGuid, TRACELOG_GUID_ENABLE);

    if (NT_SUCCESS(Status))
    {
        WmipLockEventControl();

        /* A session that stops turns off its providers with the lock held */
        if (Session->IsCollecting)
            Status = WmipSwitchProvider(&Request->Guid, Request->TraceHandle, Request->Enable);
        else
            Status = STATUS_WMI_INSTANCE_NOT_FOUND;

        WmipUnlockEventControl();
    }

    WmipDereferenceSession(Session);
    return Status;
}

/**
 * @brief Turns off all providers of a session that is about to stop.
 */
VOID
NTAPI
WmipDisableSessionProviders(
    _In_ PWMIP_TRACE_SESSION Session)
{
    PWMIP_ENABLED_PROVIDER Provider;
    PLIST_ENTRY Entry, Next;

    WmipLockEventControl();
    for (Entry = EnabledProviderList.Flink; Entry != &EnabledProviderList; Entry = Next)
    {
        Next = Entry->Flink;
        Provider = CONTAINING_RECORD(Entry, WMIP_ENABLED_PROVIDER, ListEntry);
        if ((USHORT)Provider->TraceHandle != Session->Id)
            continue;

        RemoveEntryList(Entry);
        WmipNotifyProviders(&Provider->Guid, Provider->TraceHandle, FALSE);
        ExFreePoolWithTag(Provider, TAG_WMI_TRACE);
    }
    WmipUnlockEventControl();
}

/**
 * @brief Completes a list of the known GUIDs with the trace providers and what they are set to.
 */
VOID
NTAPI
WmipListTraceProviders(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount)
{
    PWMIP_ENABLED_PROVIDER Provider;
    TRACEHANDLE TraceHandle;
    PLIST_ENTRY Entry;
    LPCGUID Guid;
    ULONG i;

    WmipLockEventControl();

    /* The ones that nobody registered yet */
    for (Entry = EnabledProviderList.Flink;
         Entry != &EnabledProviderList;
         Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_ENABLED_PROVIDER, ListEntry);
        if (!WmipIsDataBlockProvided(&Provider->Guid, 0) &&
            !WmipIsTraceProvider(&Provider->Guid))
        {
            WmipAddGuidToList(List, MaximumCount, &Provider->Guid);
        }
    }

    for (i = 0; i < List->ReturnedCount; i++)
    {
        Guid = &List->Entries[i].Guid;
        TraceHandle = WmipGetProviderTraceHandle(Guid);
        if (!TraceHandle && !WmipIsTraceProvider(Guid) && !WmipIsKernelTraceProvider(Guid))
            continue;

        List->Entries[i].Trace.IsProvider = TRUE;
        List->Entries[i].Trace.SessionId = (USHORT)TraceHandle;
        List->Entries[i].Trace.EnableLevel = (UCHAR)(TraceHandle >> 16);
        List->Entries[i].Trace.EnableFlags = (ULONG)(TraceHandle >> 32);
        List->Entries[i].Trace.IsEnabled = (TraceHandle != 0);
    }

    WmipUnlockEventControl();
}

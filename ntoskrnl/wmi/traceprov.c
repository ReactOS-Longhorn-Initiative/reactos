/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Turns event trace providers on and off
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#define _WMIKM_
#include <evntrace.h>
#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

/* Protected by the event control lock */
static LIST_ENTRY TraceProviderList = { &TraceProviderList, &TraceProviderList };

/* Writes the events of the security log, there always is just one source */
static const GUID SecurityProviderId =
    { 0x54849625, 0x5478, 0x4994, { 0xA5, 0xBA, 0x3E, 0x3B, 0x03, 0x28, 0xC3, 0x0D } };
static WMIP_TRACE_PROVIDER SecurityProvider;

/* PROVIDERS ******************************************************************/

static
VOID
WmipAddProvider(
    _Out_ PWMIP_TRACE_PROVIDER Provider,
    _In_ LPCGUID Guid,
    _In_ BOOLEAN IsForMessages)
{
    RtlZeroMemory(Provider, sizeof(*Provider));
    Provider->Guid = *Guid;
    Provider->IsForMessages = IsForMessages;
    InitializeListHead(&Provider->Registrations);
    InsertTailList(&TraceProviderList, &Provider->ListEntry);
}

VOID
NTAPI
WmipInitializeTraceProviders(VOID)
{
    WmipAddProvider(&SecurityProvider, &SecurityProviderId, FALSE);
    SecurityProvider.IsPermanent = TRUE;
}

BOOLEAN
NTAPI
WmipIsSecurityProvider(
    _In_ LPCGUID Guid)
{
    return IsEqualGUID(Guid, &SecurityProviderId);
}

PWMIP_TRACE_PROVIDER
NTAPI
WmipGetSecurityProvider(VOID)
{
    return &SecurityProvider;
}

/**
 * @brief Finds a provider that is on or registered. The caller holds the event control lock.
 */
PWMIP_TRACE_PROVIDER
NTAPI
WmipGetProvider(
    _In_ LPCGUID Guid,
    _In_ BOOLEAN IsForMessages,
    _In_ BOOLEAN Create)
{
    PWMIP_TRACE_PROVIDER Provider;
    PLIST_ENTRY Entry;

    for (Entry = TraceProviderList.Flink; Entry != &TraceProviderList; Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_TRACE_PROVIDER, ListEntry);
        if ((Provider->IsForMessages == IsForMessages) && IsEqualGUID(&Provider->Guid, Guid))
            return Provider;
    }

    if (!Create)
        return NULL;

    Provider = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Provider), TAG_WMI_TRACE);
    if (Provider)
        WmipAddProvider(Provider, Guid, IsForMessages);

    return Provider;
}

/**
 * @brief Frees a provider that is off and that nobody has registered anymore.
 */
VOID
NTAPI
WmipReleaseProvider(
    _In_ PWMIP_TRACE_PROVIDER Provider)
{
    if (Provider->IsPermanent ||
        Provider->Combined.IsEnabled ||
        !IsListEmpty(&Provider->Registrations))
    {
        return;
    }

    RemoveEntryList(&Provider->ListEntry);
    ExFreePoolWithTag(Provider, TAG_WMI_TRACE);
}

static
TRACEHANDLE
WmipMakeTraceHandle(
    _In_ PTRACE_ENABLE_INFO Settings)
{
    return Settings->LoggerId |
           ((ULONG)Settings->Level << 16) |
           (Settings->MatchAnyKeyword << 32);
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
    PWMIP_TRACE_PROVIDER Provider = WmipGetProvider(Guid, FALSE, FALSE);

    if (!Provider || !Provider->Last.IsEnabled)
        return 0;

    return WmipMakeTraceHandle(&Provider->Last);
}

/**
 * @brief Tells a new provider what it is set to.
 */
VOID
NTAPI
WmipFillProviderSettings(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _Inout_ PWMI_TRACE_ENABLE_MESSAGE Message)
{
    Message->Settings = Provider->Combined;
    Message->Classic.SessionId = Provider->Last.LoggerId;
    Message->Classic.Level = Provider->Last.Level;
    Message->Classic.IsPrivate = 0;
    Message->Classic.Flags = (ULONG)Provider->Last.MatchAnyKeyword;
    Message->Classic.IsEnabled = Provider->Last.IsEnabled;
}

/* SWITCHING ******************************************************************/

/**
 * @brief Tells everybody who registered this classic provider, in the kernel and in applications.
 */
static
VOID
WmipNotifyClassicProviders(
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

/**
 * @brief Finds the slot of a session, or with NULL a free one.
 */
static
PTRACE_ENABLE_INFO
WmipFindSessionSlot(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _In_opt_ PULONG SessionId)
{
    PTRACE_ENABLE_INFO Slot;
    ULONG i;

    for (i = 0; i < WMIP_MAX_PROVIDER_SESSIONS; i++)
    {
        Slot = &Provider->Sessions[i];
        if (SessionId ? (Slot->IsEnabled && (Slot->LoggerId == *SessionId)) : !Slot->IsEnabled)
            return Slot;
    }

    return NULL;
}

/**
 * @brief Works out what a provider has to write so every session gets what it asked for.
 */
static
VOID
WmipCombineSessions(
    _Inout_ PWMIP_TRACE_PROVIDER Provider)
{
    TRACE_ENABLE_INFO Combined = { 0 };
    PTRACE_ENABLE_INFO Slot;
    ULONG i;

    Combined.MatchAllKeyword = (ULONGLONG)-1;
    for (i = 0; i < WMIP_MAX_PROVIDER_SESSIONS; i++)
    {
        Slot = &Provider->Sessions[i];
        if (!Slot->IsEnabled)
            continue;

        Combined.IsEnabled = TRUE;
        Combined.Level = max(Combined.Level, Slot->Level);
        Combined.MatchAnyKeyword |= Slot->MatchAnyKeyword;
        Combined.MatchAllKeyword &= Slot->MatchAllKeyword;
    }

    Provider->Combined = Combined;
}

/**
 * @brief Changes a provider for a session of the kernel. The caller holds the event control lock.
 */
static
NTSTATUS
WmipChangeProvider(
    _Inout_ PWMIP_TRACE_PROVIDER Provider,
    _In_ PWMIP_TRACE_SESSION Session,
    _Inout_ PWMI_TRACE_ENABLE_MESSAGE Message,
    _In_ PTRACE_ENABLE_INFO Original)
{
    LPCGUID SecureSession = NULL;
    PTRACE_ENABLE_INFO Slot;

    Slot = WmipFindSessionSlot(Provider, &Session->Id);
    if (!Slot)
    {
        if (!Original->IsEnabled)
            return STATUS_NOT_FOUND;

        Slot = WmipFindSessionSlot(Provider, NULL);
        if (!Slot)
            return STATUS_INSUFFICIENT_RESOURCES;
    }

    *Slot = Message->Settings;
    Provider->Last = *Original;
    WmipCombineSessions(Provider);

    /* The applications get everything that their events are needed for, not just the change */
    Message->Settings = Provider->Combined;
    if (Original->IsEnabled && (Session->Mode & EVENT_TRACE_SECURE_MODE))
        SecureSession = &Session->InstanceGuid;

    Message->Header.ReceiverCount =
        WmipSendProviderSettings(Provider,
                                 Message,
                                 (UCHAR)(1 << (Slot - Provider->Sessions)),
                                 SecureSession);

    WmipNotifyClassicProviders(&Provider->Guid,
                               WmipMakeTraceHandle(Original),
                               !!Original->IsEnabled);
    return STATUS_SUCCESS;
}

/**
 * @brief Turns a provider on or off for a session.
 *
 * Classic callers only know one session for each provider, so they can't turn off a provider
 * that belongs to another session by now.
 */
NTSTATUS
NTAPI
WmipSwitchTraceProvider(
    _Inout_ PWMI_TRACE_ENABLE_MESSAGE Message,
    _In_ BOOLEAN IsClassic)
{
    LPCGUID Guid = &Message->Header.TargetGuid;
    TRACE_ENABLE_INFO Original = Message->Settings;
    BOOLEAN IsPrivate = !!(Original.LoggerId & WMI_TRACE_PRIVATE_SESSION);
    PWMIP_TRACE_SESSION Session = NULL;
    PWMIP_TRACE_PROVIDER Provider;
    NTSTATUS Status;

    if ((Message->Header.Size < sizeof(*Message)) ||
        (Message->Header.Size - sizeof(*Message) > MAX_EVENT_FILTER_DATA_SIZE) ||
        (Message->Header.WantsReply == TRUE))
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (!IsPrivate)
    {
        /* The kernel session has its flags instead of providers */
        if (Original.LoggerId == WMIP_KERNEL_SESSION_ID)
            return STATUS_ACCESS_DENIED;

        Session = WmipReferenceSession(Original.LoggerId);
        if (!Session)
            return STATUS_WMI_INSTANCE_NOT_FOUND;
    }

    Status = WmipCheckTraceAccess(Guid, TRACELOG_GUID_ENABLE);
    if (NT_SUCCESS(Status) && Session)
        Status = WmipCheckTraceAccess(&Session->InstanceGuid, TRACELOG_GUID_ENABLE);
    if (!NT_SUCCESS(Status))
        goto Exit;

    Message->Header.SourceProcessId = HandleToUlong(PsGetCurrentProcessId());
    Message->Classic.SessionId = Original.LoggerId & ~WMI_TRACE_PRIVATE_SESSION;
    Message->Classic.Level = Original.Level;
    Message->Classic.IsPrivate = IsPrivate;
    Message->Classic.Flags = (ULONG)Original.MatchAnyKeyword;
    Message->Classic.IsEnabled = Original.IsEnabled;

    if (!Message->Settings.MatchAnyKeyword)
        Message->Settings.MatchAnyKeyword = (ULONGLONG)-1;
    if (!Message->Settings.Level)
        Message->Settings.Level = MAXUCHAR;

    WmipLockEventControl();

    Provider = WmipGetProvider(Guid, FALSE, !IsPrivate && Original.IsEnabled);
    if (!Provider)
    {
        Status = (!IsPrivate && Original.IsEnabled) ? STATUS_NO_MEMORY : STATUS_WMI_GUID_NOT_FOUND;
    }
    else if (IsPrivate)
    {
        Message->Header.ReceiverCount = WmipSendProviderSettings(Provider, Message, 0, NULL);
    }
    else
    {
        /* A session that stops turns off its providers with the lock held */
        if (!Session->IsCollecting)
            Status = STATUS_WMI_INSTANCE_NOT_FOUND;
        else if (IsClassic && !Original.IsEnabled && (Provider->Last.LoggerId != Session->Id))
            Status = STATUS_NOT_FOUND;
        else
            Status = WmipChangeProvider(Provider, Session, Message, &Original);

        WmipReleaseProvider(Provider);
    }

    WmipUnlockEventControl();

Exit:
    if (Session)
        WmipDereferenceSession(Session);
    return Status;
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
    WMI_TRACE_ENABLE_MESSAGE Message = { { 0 } };

    *OutputLength = 0;
    if (InputLength < RTL_SIZEOF_THROUGH_FIELD(WMI_ENABLE_TRACE_PROVIDER, Enable))
        return STATUS_UNSUCCESSFUL;

    if ((USHORT)Request->TraceHandle == WMI_KERNEL_SESSION_HANDLE)
        return STATUS_ACCESS_DENIED;
    if ((USHORT)Request->TraceHandle >= WMIP_MAX_TRACE_SESSIONS)
        return STATUS_WMI_INSTANCE_NOT_FOUND;

    Message.Header.Type = WMI_TRACE_MESSAGE_ENABLE;
    Message.Header.Size = sizeof(Message);
    Message.Header.TargetGuid = Request->Guid;
    Message.Settings.IsEnabled = !!Request->Enable;
    Message.Settings.LoggerId = (USHORT)Request->TraceHandle;
    Message.Settings.Level = (UCHAR)(Request->TraceHandle >> 16);
    Message.Settings.MatchAnyKeyword = (ULONG)(Request->TraceHandle >> 32);
    return WmipSwitchTraceProvider(&Message, TRUE);
}

/**
 * @brief Turns off all providers of a session that is about to stop.
 */
VOID
NTAPI
WmipDisableSessionProviders(
    _In_ PWMIP_TRACE_SESSION Session)
{
    WMI_TRACE_ENABLE_MESSAGE Message = { { 0 } };
    PWMIP_TRACE_PROVIDER Provider;
    PTRACE_ENABLE_INFO Slot;
    TRACEHANDLE TraceHandle;
    PLIST_ENTRY Entry, Next;

    Message.Header.Type = WMI_TRACE_MESSAGE_ENABLE;
    Message.Header.Size = sizeof(Message);

    WmipLockEventControl();
    for (Entry = TraceProviderList.Flink; Entry != &TraceProviderList; Entry = Next)
    {
        Next = Entry->Flink;
        Provider = CONTAINING_RECORD(Entry, WMIP_TRACE_PROVIDER, ListEntry);

        TraceHandle = 0;
        if (Provider->Last.IsEnabled && (Provider->Last.LoggerId == Session->Id))
        {
            TraceHandle = WmipMakeTraceHandle(&Provider->Last);
            RtlZeroMemory(&Provider->Last, sizeof(Provider->Last));
        }

        Slot = WmipFindSessionSlot(Provider, &Session->Id);
        if (Slot)
        {
            Slot->IsEnabled = FALSE;
            WmipCombineSessions(Provider);

            Message.Header.TargetGuid = Provider->Guid;
            Message.Settings = Provider->Combined;
            WmipSendProviderSettings(Provider, &Message, 0, NULL);
        }

        if (TraceHandle)
            WmipNotifyClassicProviders(&Provider->Guid, TraceHandle, FALSE);
        if (Slot)
            WmipReleaseProvider(Provider);
    }
    WmipUnlockEventControl();
}

/* LISTS **********************************************************************/

/**
 * @brief Completes a list of the known GUIDs with the trace providers and what they are set to.
 */
VOID
NTAPI
WmipListTraceProviders(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount)
{
    PWMIP_TRACE_PROVIDER Provider;
    TRACEHANDLE TraceHandle;
    PLIST_ENTRY Entry;
    LPCGUID Guid;
    ULONG i;

    WmipLockEventControl();

    /* The ones that no classic provider registered */
    for (Entry = TraceProviderList.Flink; Entry != &TraceProviderList; Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_TRACE_PROVIDER, ListEntry);
        if (!Provider->IsForMessages &&
            !WmipIsDataBlockProvided(&Provider->Guid, 0) &&
            !WmipIsTraceProvider(&Provider->Guid))
        {
            WmipAddGuidToList(List, MaximumCount, &Provider->Guid);
        }
    }

    for (i = 0; i < List->ReturnedCount; i++)
    {
        Guid = &List->Entries[i].Guid;
        if (!WmipGetProvider(Guid, FALSE, FALSE) &&
            !WmipIsTraceProvider(Guid) &&
            !WmipIsKernelTraceProvider(Guid))
        {
            continue;
        }

        TraceHandle = WmipGetProviderTraceHandle(Guid);
        List->Entries[i].Trace.IsProvider = TRUE;
        List->Entries[i].Trace.SessionId = (USHORT)TraceHandle;
        List->Entries[i].Trace.EnableLevel = (UCHAR)(TraceHandle >> 16);
        List->Entries[i].Trace.EnableFlags = (ULONG)(TraceHandle >> 32);
        List->Entries[i].Trace.IsEnabled = (TraceHandle != 0);
    }

    WmipUnlockEventControl();
}

/**
 * @brief Gets room for the next part of a report, or NULL if the buffer is too small.
 */
static
PVOID
WmipExtendReport(
    _Inout_ PWMIP_PROVIDER_REPORT Report,
    _In_ ULONG Size)
{
    PVOID Output = (Report->Used + Size <= Report->Size) ? Report->Buffer + Report->Used : NULL;

    Report->Used += Size;
    return Output;
}

static
PTRACE_PROVIDER_INSTANCE_INFO
WmipAddInstance(
    _Inout_ PWMIP_PROVIDER_REPORT Report,
    _In_ ULONG Flags,
    _In_ ULONG ProcessId)
{
    PTRACE_PROVIDER_INSTANCE_INFO Previous = Report->LastInstance, Instance;

    Instance = WmipExtendReport(Report, sizeof(*Instance));
    if (Instance)
    {
        if (Previous)
            Previous->NextOffset = (ULONG)((PUCHAR)Instance - (PUCHAR)Previous);

        Instance->Flags = Flags;
        Instance->Pid = ProcessId;
    }

    Report->LastInstance = Instance;
    Report->InstanceCount++;
    return Instance;
}

/**
 * @brief Adds an instance and the sessions that get its events.
 */
VOID
NTAPI
WmipReportInstance(
    _Inout_ PWMIP_PROVIDER_REPORT Report,
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _In_ ULONG Flags,
    _In_ ULONG ProcessId,
    _In_ UCHAR SessionMask)
{
    PTRACE_PROVIDER_INSTANCE_INFO Instance = WmipAddInstance(Report, Flags, ProcessId);
    PTRACE_ENABLE_INFO Settings;
    ULONG i;

    for (i = 0; i < WMIP_MAX_PROVIDER_SESSIONS; i++)
    {
        if (!Provider->Sessions[i].IsEnabled || !(SessionMask & (1 << i)))
            continue;

        Settings = WmipExtendReport(Report, sizeof(*Settings));
        if (Settings)
            *Settings = Provider->Sessions[i];
        if (Instance)
            Instance->EnableCount++;
    }
}

/**
 * @brief Adds an instance that only knows the last session.
 */
VOID
NTAPI
WmipReportClassicInstance(
    _Inout_ PWMIP_PROVIDER_REPORT Report,
    _In_opt_ PWMIP_TRACE_PROVIDER Provider,
    _In_ ULONG Flags,
    _In_ ULONG ProcessId)
{
    PTRACE_PROVIDER_INSTANCE_INFO Instance = WmipAddInstance(Report, Flags, ProcessId);
    PTRACE_ENABLE_INFO Settings;

    if (!Provider || !Provider->Last.IsEnabled)
        return;

    Settings = WmipExtendReport(Report, sizeof(*Settings));
    if (Settings)
    {
        Settings->IsEnabled = TRUE;
        Settings->Level = Provider->Last.Level;
        Settings->LoggerId = Provider->Last.LoggerId;
        Settings->MatchAnyKeyword = Provider->Last.MatchAnyKeyword;
    }
    if (Instance)
        Instance->EnableCount = 1;
}

/**
 * @brief Tells who registered a provider, and which sessions get the events.
 */
NTSTATUS
NTAPI
WmipDescribeTraceProvider(
    _In_ LPCGUID Guid,
    _Out_writes_bytes_(Size) PVOID Buffer,
    _In_ ULONG Size,
    _Out_ PULONG ReturnSize)
{
    WMIP_PROVIDER_REPORT Report = { Buffer, Size };
    PTRACE_GUID_INFO Header;
    PWMIP_TRACE_PROVIDER Provider;

    *ReturnSize = 0;
    RtlZeroMemory(Buffer, Size);
    Header = WmipExtendReport(&Report, sizeof(*Header));

    WmipLockEventControl();

    Provider = WmipGetProvider(Guid, FALSE, FALSE);
    if (Provider)
        WmipDescribeRegistrations(Provider, &Report);

    WmipDescribeClassicProviders(Guid, Provider, &Report);
    if (WmipIsKernelTraceProvider(Guid))
        WmipReportClassicInstance(&Report, Provider, TRACE_PROVIDER_FLAG_LEGACY, 0);

    if (Provider && !Report.InstanceCount)
    {
        /* Nobody is there yet. It isn't known what kind of provider will come, so list both */
        WmipReportInstance(&Report, Provider, TRACE_PROVIDER_FLAG_PRE_ENABLE, 0, MAXUCHAR);
        WmipReportClassicInstance(&Report,
                                  Provider,
                                  TRACE_PROVIDER_FLAG_PRE_ENABLE | TRACE_PROVIDER_FLAG_LEGACY,
                                  0);

        /* The room for the settings is there even if they are off */
        if (!Provider->Last.IsEnabled)
            WmipExtendReport(&Report, sizeof(TRACE_ENABLE_INFO));
    }

    WmipUnlockEventControl();

    if (!Report.InstanceCount)
        return STATUS_WMI_GUID_NOT_FOUND;

    *ReturnSize = Report.Used;
    if (Report.Used > Size)
        return STATUS_BUFFER_TOO_SMALL;

    Header->InstanceCount = Report.InstanceCount;
    return STATUS_SUCCESS;
}

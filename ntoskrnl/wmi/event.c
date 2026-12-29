/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Delivers the events of WMI providers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#include <wmiioctl.h>
#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

#define WMIP_EVENT_QUEUE_GRANULARITY 0x4000
#define WMIP_EVENT_QUEUE_LIMIT 0x80000

typedef struct _WMIP_PENDING_EVENT
{
    LIST_ENTRY ListEntry;
    PWNODE_HEADER Wnode;
} WMIP_PENDING_EVENT, *PWMIP_PENDING_EVENT;

/* Drivers write events at DISPATCH_LEVEL, the worker takes them from here */
static KSPIN_LOCK PendingEventLock;
static LIST_ENTRY PendingEventList = { &PendingEventList, &PendingEventList };
static LONG PendingEventCount;
static WORK_QUEUE_ITEM EventWorkItem;

/* Protects the list and the event queues. The cancel spin lock protects the waiting IRPs */
static FAST_MUTEX ListenerLock;
static LIST_ENTRY ListenerList = { &ListenerList, &ListenerList };

/* The objects that were opened for queries, also protected by the listener lock */
static LIST_ENTRY ReaderList = { &ReaderList, &ReaderList };

/* The trace providers of applications, protected by the same lock */
static LIST_ENTRY TraceProviderList = { &TraceProviderList, &TraceProviderList };

/* Held while drivers are told to turn events or collection on or off */
static KMUTEX EventControlMutex;

VOID
NTAPI
WmipLockEventControl(VOID)
{
    KeWaitForSingleObject(&EventControlMutex, Executive, KernelMode, FALSE, NULL);
}

VOID
NTAPI
WmipUnlockEventControl(VOID)
{
    KeReleaseMutex(&EventControlMutex, FALSE);
}

/**
 * @brief Moves on to the next object in a list for the same GUID, and lets go of the current one.
 */
static
PWMIP_GUID_OBJECT
WmipNextListener(
    _In_ PLIST_ENTRY ListHead,
    _In_ LPCGUID Guid,
    _In_opt_ PWMIP_GUID_OBJECT Current)
{
    PWMIP_GUID_OBJECT GuidObject = NULL;
    PLIST_ENTRY Entry;

    ExAcquireFastMutex(&ListenerLock);
    for (Entry = Current ? Current->ListenerLink.Flink : ListHead->Flink;
         Entry != ListHead;
         Entry = Entry->Flink)
    {
        GuidObject = CONTAINING_RECORD(Entry, WMIP_GUID_OBJECT, ListenerLink);
        if (IsEqualGUID(&GuidObject->Guid, Guid) && ObReferenceObjectSafe(GuidObject))
            break;

        GuidObject = NULL;
    }
    ExReleaseFastMutex(&ListenerLock);

    if (Current)
        ObDereferenceObject(Current);

    return GuidObject;
}

/**
 * @brief Tells if anybody waits for the events of a data block, or has it open for queries.
 */
BOOLEAN
NTAPI
WmipHasListener(
    _In_ LPCGUID Guid,
    _In_ BOOLEAN IsReader)
{
    PLIST_ENTRY ListHead = IsReader ? &ReaderList : &ListenerList;
    PWMIP_GUID_OBJECT GuidObject;
    BOOLEAN IsFound = FALSE;
    PLIST_ENTRY Entry;

    ExAcquireFastMutex(&ListenerLock);
    for (Entry = ListHead->Flink; !IsFound && (Entry != ListHead); Entry = Entry->Flink)
    {
        GuidObject = CONTAINING_RECORD(Entry, WMIP_GUID_OBJECT, ListenerLink);
        IsFound = IsEqualGUID(&GuidObject->Guid, Guid);
    }
    ExReleaseFastMutex(&ListenerLock);

    return IsFound;
}

static
VOID
WmipDetachIrpObjects(
    _In_ PIRP Irp)
{
    PWMIP_IRP_CONTEXT IrpContext;
    PLIST_ENTRY ListEntry;
    PWMIP_GUID_OBJECT GuidObject;

    /* Get the IRP context */
    IrpContext = (PWMIP_IRP_CONTEXT)Irp->Tail.Overlay.DriverContext;

    /* Loop all GUID objects attached to this IRP */
    for (ListEntry = IrpContext->GuidObjectListHead.Flink;
         ListEntry != &IrpContext->GuidObjectListHead;
         ListEntry = ListEntry->Flink)
    {
        /* Get the GUID object */
        GuidObject = CONTAINING_RECORD(ListEntry, WMIP_GUID_OBJECT, IrpLink);

        /* Make sure the IRP matches and clear it */
        ASSERT(GuidObject->Irp == Irp);
        GuidObject->Irp = NULL;

        /* Remove the entry */
        RemoveEntryList(ListEntry);
    }
}

static DRIVER_CANCEL WmipCancelEventIrp;

static
VOID
NTAPI
WmipCancelEventIrp(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    /* Clear the list */
    WmipDetachIrpObjects(Irp);

    /* Release the cancel spin lock */
    IoReleaseCancelSpinLock(Irp->CancelIrql);

    /* Set the status to cancelled and complete the IRP */
    Irp->IoStatus.Status = STATUS_CANCELLED;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
}

/**
 * @brief Takes the IRP that waits for events of an object, unless it gets canceled right now.
 */
static
PIRP
WmipTakeEventIrp(
    _In_ PWMIP_GUID_OBJECT GuidObject)
{
    KIRQL OldIrql;
    PIRP Irp;

    IoAcquireCancelSpinLock(&OldIrql);
    Irp = GuidObject->Irp;
    if (Irp)
    {
        WmipDetachIrpObjects(Irp);
        if (!IoSetCancelRoutine(Irp, NULL))
            Irp = NULL;
    }
    IoReleaseCancelSpinLock(OldIrql);

    return Irp;
}

static
VOID
WmipFailEventIrp(
    _In_ PWMIP_GUID_OBJECT GuidObject)
{
    PIRP Irp = WmipTakeEventIrp(GuidObject);

    if (!Irp)
        return;

    Irp->IoStatus.Status = STATUS_INVALID_HANDLE;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
}

static
VOID
WmipAttachObject(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ BOOLEAN IsReader)
{
    GuidObject->IsReader = IsReader;

    WmipLockEventControl();

    ExAcquireFastMutex(&ListenerLock);
    InsertTailList(IsReader ? &ReaderList : &ListenerList, &GuidObject->ListenerLink);
    ExReleaseFastMutex(&ListenerLock);

    WmipControlProviders(&GuidObject->Guid, IsReader, TRUE);

    WmipUnlockEventControl();
}

/**
 * @brief Adds an object that was opened for queries. The first one starts the collection.
 */
VOID
NTAPI
WmipAttachReader(
    _Inout_ PWMIP_GUID_OBJECT GuidObject)
{
    WmipAttachObject(GuidObject, TRUE);
}

/**
 * @brief Adds an object to the listeners. The first one has the drivers turn on their events.
 */
VOID
NTAPI
WmipAttachListener(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ BOOLEAN IsKernelObject)
{
    GuidObject->IsKernelObject = IsKernelObject;
    WmipAttachObject(GuidObject, FALSE);
}

/**
 * @brief Adds an object that registers a trace provider. Returns its handle if it already is on.
 */
TRACEHANDLE
NTAPI
WmipAttachTraceProvider(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ ULONG64 Cookie)
{
    TRACEHANDLE TraceHandle;

    GuidObject->IsTraceProvider = TRUE;
    GuidObject->ProviderCookie = Cookie;
    GuidObject->ProcessId = HandleToUlong(PsGetCurrentProcessId());

    WmipLockEventControl();

    ExAcquireFastMutex(&ListenerLock);
    InsertTailList(&TraceProviderList, &GuidObject->ListenerLink);
    ExReleaseFastMutex(&ListenerLock);

    TraceHandle = WmipGetProviderTraceHandle(&GuidObject->Guid);

    WmipUnlockEventControl();
    return TraceHandle;
}

/**
 * @brief Tells if an application registered this trace provider.
 */
BOOLEAN
NTAPI
WmipIsTraceProvider(
    _In_ LPCGUID Guid)
{
    PWMIP_GUID_OBJECT GuidObject = WmipNextListener(&TraceProviderList, Guid, NULL);

    if (!GuidObject)
        return FALSE;

    ObDereferenceObject(GuidObject);
    return TRUE;
}

/**
 * @brief Lists the applications that registered a classic trace provider.
 */
VOID
NTAPI
WmipDescribeClassicProviders(
    _In_ LPCGUID Guid,
    _In_opt_ PWMIP_TRACE_PROVIDER Provider,
    _Inout_ PWMIP_PROVIDER_REPORT Report)
{
    PWMIP_GUID_OBJECT GuidObject = NULL;

    while ((GuidObject = WmipNextListener(&TraceProviderList, Guid, GuidObject)))
    {
        WmipReportClassicInstance(Report,
                                  Provider,
                                  TRACE_PROVIDER_FLAG_LEGACY,
                                  GuidObject->ProcessId);
    }
}

/**
 * @brief Adds the open GUIDs of one list that no driver provides, each GUID once.
 */
_Requires_lock_held_(ListenerLock)
static
VOID
WmipListUnprovidedGuids(
    _In_ PLIST_ENTRY ListHead,
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount)
{
    const PLIST_ENTRY Lists[] = { &ListenerList, &ReaderList, &TraceProviderList };
    PWMIP_GUID_OBJECT GuidObject, Other;
    PLIST_ENTRY Entry, OtherEntry;
    BOOLEAN IsListed;
    ULONG i;

    for (Entry = ListHead->Flink; Entry != ListHead; Entry = Entry->Flink)
    {
        GuidObject = CONTAINING_RECORD(Entry, WMIP_GUID_OBJECT, ListenerLink);
        IsListed = WmipIsDataBlockProvided(&GuidObject->Guid, 0);

        /* Look for it in the lists that come first, and in this one up to here */
        for (i = 0; !IsListed && (i < RTL_NUMBER_OF(Lists)); i++)
        {
            for (OtherEntry = Lists[i]->Flink;
                 !IsListed && (OtherEntry != Lists[i]) && (OtherEntry != Entry);
                 OtherEntry = OtherEntry->Flink)
            {
                Other = CONTAINING_RECORD(OtherEntry, WMIP_GUID_OBJECT, ListenerLink);
                IsListed = IsEqualGUID(&Other->Guid, &GuidObject->Guid);
            }

            if (Lists[i] == ListHead)
                break;
        }

        if (!IsListed)
            WmipAddGuidToList(List, MaximumCount, &GuidObject->Guid);
    }
}

/**
 * @brief Lists the GUIDs that are only known because somebody has them open.
 */
VOID
NTAPI
WmipListOpenGuids(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount)
{
    ExAcquireFastMutex(&ListenerLock);
    WmipListUnprovidedGuids(&ListenerList, List, MaximumCount);
    WmipListUnprovidedGuids(&ReaderList, List, MaximumCount);
    WmipListUnprovidedGuids(&TraceProviderList, List, MaximumCount);
    ExReleaseFastMutex(&ListenerLock);
}

/**
 * @brief Cleans up an object that is about to go away. Does nothing if it never was attached.
 */
VOID
NTAPI
WmipDetachListener(
    _Inout_ PWMIP_GUID_OBJECT GuidObject)
{
    if (!GuidObject->ListenerLink.Flink)
        return;

    WmipLockEventControl();

    ExAcquireFastMutex(&ListenerLock);
    RemoveEntryList(&GuidObject->ListenerLink);
    ExReleaseFastMutex(&ListenerLock);

    if (!GuidObject->IsTraceProvider &&
        !WmipHasListener(&GuidObject->Guid, GuidObject->IsReader))
    {
        WmipControlProviders(&GuidObject->Guid, GuidObject->IsReader, FALSE);
    }

    WmipUnlockEventControl();

    WmipFailEventIrp(GuidObject);

    if (GuidObject->Events.Buffer)
        ExFreePoolWithTag(GuidObject->Events.Buffer, TAG_WMI_PROVIDER);
}

VOID
NTAPI
WmipSetEventCallback(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ WMI_NOTIFICATION_CALLBACK Callback,
    _In_opt_ PVOID Context)
{
    ExAcquireFastMutex(&ListenerLock);
    GuidObject->Callback = Callback;
    GuidObject->CallbackContext = Context;
    ExReleaseFastMutex(&ListenerLock);
}

/**
 * @brief Keeps an event until user mode asks for it. Counts it as lost if there is no room.
 */
_Requires_lock_held_(ListenerLock)
static
BOOLEAN
WmipQueueEvent(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ PWNODE_HEADER Wnode)
{
    PWMIP_EVENT_QUEUE Queue = &GuidObject->Events;
    ULONG NewUsed, NewSize;
    PUCHAR NewBuffer;

    if (Wnode->BufferSize > WMIP_EVENT_QUEUE_LIMIT - Queue->Used)
    {
        Queue->LostCount++;
        return FALSE;
    }

    NewUsed = ALIGN_UP_BY(Queue->Used + Wnode->BufferSize, sizeof(ULONG64));
    if (NewUsed > Queue->Size)
    {
        NewSize = ALIGN_UP_BY(NewUsed, WMIP_EVENT_QUEUE_GRANULARITY);
        NewBuffer = ExAllocatePoolWithTag(PagedPool, NewSize, TAG_WMI_PROVIDER);
        if (!NewBuffer)
        {
            Queue->LostCount++;
            return FALSE;
        }

        RtlZeroMemory(NewBuffer, NewSize);
        if (Queue->Buffer)
        {
            RtlCopyMemory(NewBuffer, Queue->Buffer, Queue->Used);
            ExFreePoolWithTag(Queue->Buffer, TAG_WMI_PROVIDER);
        }

        Queue->Buffer = NewBuffer;
        Queue->Size = NewSize;
    }

    RtlCopyMemory(Queue->Buffer + Queue->Used, Wnode, Wnode->BufferSize);
    Queue->Used = NewUsed;
    KeSetEvent(&GuidObject->Event, IO_NO_INCREMENT, FALSE);
    return TRUE;
}

/**
 * @brief Writes a node that only tells how much room the events need.
 */
static
ULONG
WmipSetTooSmall(
    _Out_ PWNODE_TOO_SMALL TooSmall,
    _In_ ULONG SizeNeeded)
{
    RtlZeroMemory(TooSmall, sizeof(*TooSmall));
    TooSmall->WnodeHeader.BufferSize = sizeof(*TooSmall);
    TooSmall->WnodeHeader.Flags = WNODE_FLAG_TOO_SMALL;
    TooSmall->SizeNeeded = SizeNeeded;
    return sizeof(*TooSmall);
}

/**
 * @brief Gives an event to the IRP that waits for it, or queues it.
 */
static
BOOLEAN
WmipDeliverEvent(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ PWNODE_HEADER Wnode)
{
    WMI_NOTIFICATION_CALLBACK Callback;
    BOOLEAN IsDelivered = TRUE;
    ULONG OutputLength;
    PVOID Context;
    PIRP Irp;

    ExAcquireFastMutex(&ListenerLock);

    if (GuidObject->IsKernelObject)
    {
        Callback = GuidObject->Callback;
        Context = GuidObject->CallbackContext;
        ExReleaseFastMutex(&ListenerLock);

        if (Callback)
            Callback(Wnode, Context);

        return TRUE;
    }

    Irp = WmipTakeEventIrp(GuidObject);
    if (Irp)
    {
        OutputLength =
            IoGetCurrentIrpStackLocation(Irp)->Parameters.DeviceIoControl.OutputBufferLength;

        if (Wnode->BufferSize <= OutputLength)
        {
            RtlCopyMemory(Irp->AssociatedIrp.SystemBuffer, Wnode, Wnode->BufferSize);
            Irp->IoStatus.Information = Wnode->BufferSize;
        }
        else
        {
            Irp->IoStatus.Information = WmipSetTooSmall(Irp->AssociatedIrp.SystemBuffer,
                                                        Wnode->BufferSize);
            IsDelivered = WmipQueueEvent(GuidObject, Wnode);
        }

        Irp->IoStatus.Status = STATUS_SUCCESS;
        IoCompleteRequest(Irp, IO_NO_INCREMENT);
    }
    else
    {
        IsDelivered = WmipQueueEvent(GuidObject, Wnode);
    }

    ExReleaseFastMutex(&ListenerLock);
    return IsDelivered;
}

/**
 * @brief Copies the queued events of some objects to one buffer, ordered by time.
 */
_Requires_lock_held_(ListenerLock)
static
VOID
WmipCopyEvents(
    _In_reads_(Count) PWMIP_GUID_OBJECT *Objects,
    _In_ ULONG Count,
    _Out_ PUCHAR Output)
{
    PWNODE_HEADER Wnode, Oldest, Last = NULL;
    PWMIP_EVENT_QUEUE Queue;
    ULONG NodeSize, i, From;

    for (i = 0; i < Count; i++)
    {
        Queue = &Objects[i]->Events;
        Queue->ReadOffset = 0;
        if (!Queue->Used)
            continue;

        /* The first event tells how many were lost, in the upper half of the version */
        Wnode = (PWNODE_HEADER)Queue->Buffer;
        Wnode->Version = (Wnode->Version & MAXUSHORT) | (Queue->LostCount << 16);
        Queue->LostCount = 0;
    }

    for (;;)
    {
        Oldest = NULL;
        From = 0;
        for (i = 0; i < Count; i++)
        {
            Queue = &Objects[i]->Events;
            if (Queue->ReadOffset >= Queue->Used)
                continue;

            Wnode = (PWNODE_HEADER)(Queue->Buffer + Queue->ReadOffset);
            if (!Oldest || (Wnode->TimeStamp.QuadPart < Oldest->TimeStamp.QuadPart))
            {
                Oldest = Wnode;
                From = i;
            }
        }

        if (!Oldest)
            break;

        NodeSize = ALIGN_UP_BY(Oldest->BufferSize, sizeof(ULONG64));
        RtlCopyMemory(Output, Oldest, NodeSize);
        Last = (PWNODE_HEADER)Output;
        Last->Linkage = NodeSize;

        Output += NodeSize;
        Objects[From]->Events.ReadOffset += NodeSize;
    }

    if (Last)
        Last->Linkage = 0;

    for (i = 0; i < Count; i++)
    {
        Queue = &Objects[i]->Events;
        if (Queue->Buffer)
            ExFreePoolWithTag(Queue->Buffer, TAG_WMI_PROVIDER);

        Queue->Buffer = NULL;
        Queue->Size = 0;
        Queue->Used = 0;
        KeClearEvent(&Objects[i]->Event);
    }
}

/**
 * @brief Has an IRP wait until there is an event for one of the objects.
 */
_Requires_lock_held_(ListenerLock)
static
NTSTATUS
WmipQueueEventIrp(
    _Inout_ PIRP Irp,
    _In_reads_(Count) PWMIP_GUID_OBJECT *Objects,
    _In_ ULONG Count)
{
    PWMIP_IRP_CONTEXT IrpContext = (PWMIP_IRP_CONTEXT)Irp->Tail.Overlay.DriverContext;
    KIRQL OldIrql;
    ULONG i;

    IoAcquireCancelSpinLock(&OldIrql);
    if (Irp->Cancel)
    {
        IoReleaseCancelSpinLock(OldIrql);
        return STATUS_CANCELLED;
    }

    InitializeListHead(&IrpContext->GuidObjectListHead);
    for (i = 0; i < Count; i++)
    {
        Objects[i]->Irp = Irp;
        InsertTailList(&IrpContext->GuidObjectListHead, &Objects[i]->IrpLink);
    }

    IoMarkIrpPending(Irp);
    IoSetCancelRoutine(Irp, WmipCancelEventIrp);
    IoReleaseCancelSpinLock(OldIrql);

    return STATUS_PENDING;
}

/**
 * @brief Handles IOCTL_WMI_WAIT_FOR_EVENTS. Returns the queued events or waits for the next one.
 */
NTSTATUS
NTAPI
WmipWaitForEvents(
    _Inout_ PIRP Irp,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    PWMI_DATA_BLOCK_LIST Request = Buffer;
    PWMIP_GUID_OBJECT *Objects;
    ULONG HandleCount, Count = 0, SizeNeeded = 0, i, j;
    NTSTATUS Status = STATUS_SUCCESS;
    OBJECT_HANDLE_INFORMATION HandleInfo;
    PWMIP_GUID_OBJECT GuidObject;
    ACCESS_MASK NeededAccess;

    if ((InputLength < sizeof(*Request)) ||
        (*OutputLength < sizeof(WNODE_TOO_SMALL)) ||
        (Request->HandleCount > (InputLength - FIELD_OFFSET(WMI_DATA_BLOCK_LIST, Blocks)) /
                                sizeof(Request->Blocks[0])))
    {
        return STATUS_INVALID_DEVICE_REQUEST;
    }

    HandleCount = Request->HandleCount;
    Objects = ExAllocatePoolWithTag(PagedPool,
                                    max(HandleCount, 1) * sizeof(*Objects),
                                    TAG_WMI_PROVIDER);
    if (!Objects)
        return STATUS_INSUFFICIENT_RESOURCES;

    ExAcquireFastMutex(&ListenerLock);

    for (i = 0; i < HandleCount; i++)
    {
        Status = ObReferenceObjectByHandle(Request->Blocks[i].Handle,
                                           0,
                                           WmipGuidObjectType,
                                           ExGetPreviousMode(),
                                           (PVOID*)&GuidObject,
                                           &HandleInfo);
        if (!NT_SUCCESS(Status))
            goto Exit;

        /* Everybody who may register a trace provider also gets told about it */
        NeededAccess = GuidObject->IsTraceProvider ? TRACELOG_REGISTER_GUIDS : WMIGUID_NOTIFICATION;
        if ((ExGetPreviousMode() != KernelMode) && !(HandleInfo.GrantedAccess & NeededAccess))
        {
            ObDereferenceObject(GuidObject);
            Status = STATUS_ACCESS_DENIED;
            goto Exit;
        }

        /* The same object only counts once */
        for (j = 0; j < Count; j++)
        {
            if (Objects[j] == GuidObject)
                break;
        }

        if (j < Count)
        {
            ObDereferenceObject(GuidObject);
            continue;
        }

        Objects[Count++] = GuidObject;
        SizeNeeded += GuidObject->Events.Used;
    }

    /* Only one IRP can wait for an object, so an older one has to go */
    for (i = 0; i < Count; i++)
        WmipFailEventIrp(Objects[i]);

    if (!SizeNeeded)
    {
        Status = WmipQueueEventIrp(Irp, Objects, Count);
    }
    else if (SizeNeeded > *OutputLength)
    {
        *OutputLength = WmipSetTooSmall(Buffer, SizeNeeded);
    }
    else
    {
        WmipCopyEvents(Objects, Count, Buffer);
        *OutputLength = SizeNeeded;
    }

Exit:
    ExReleaseFastMutex(&ListenerLock);

    for (i = 0; i < Count; i++)
        ObDereferenceObject(Objects[i]);

    ExFreePoolWithTag(Objects, TAG_WMI_PROVIDER);
    return Status;
}

/**
 * @brief Hands a node to the trace providers or to the listeners of its GUID.
 *
 * Returns FALSE if nobody got it.
 */
BOOLEAN
NTAPI
WmipSendTraceNode(
    _Inout_ PWNODE_HEADER Wnode,
    _In_ BOOLEAN IsForProviders)
{
    PLIST_ENTRY ListHead = IsForProviders ? &TraceProviderList : &ListenerList;
    PWMIP_GUID_OBJECT GuidObject = NULL;
    BOOLEAN IsDelivered = FALSE;

    while ((GuidObject = WmipNextListener(ListHead, &Wnode->Guid, GuidObject)))
    {
        if (IsForProviders)
            ((PWMI_TRACE_CONTROL_EVENT)Wnode)->Cookie = GuidObject->ProviderCookie;

        IsDelivered |= WmipDeliverEvent(GuidObject, Wnode);
    }

    return IsDelivered;
}

/**
 * @brief Completes an event with the data and the names it lacks, and gives it to all listeners.
 */
static
VOID
WmipProcessPendingEvent(
    _Inout_ PWNODE_HEADER Wnode)
{
    PWMIP_GUID_OBJECT GuidObject = NULL;
    PWNODE_HEADER Event = Wnode;
    PWNODE_HEADER NamedEvent;

    Wnode->ClientContext = 0;
    Wnode->Linkage = 0;

    if (Wnode->Flags & WNODE_FLAG_EVENT_REFERENCE)
        Event = WmipQueryReferencedEvent((PWNODE_EVENT_REFERENCE)Wnode);

    if (Event && WmipHasListener(&Event->Guid, FALSE))
    {
        NamedEvent = WmipAddEventNames(Event);
        while ((GuidObject = WmipNextListener(&ListenerList, &NamedEvent->Guid, GuidObject)))
            WmipDeliverEvent(GuidObject, NamedEvent);

        if (NamedEvent != Event)
            ExFreePoolWithTag(NamedEvent, TAG_WMI_PROVIDER);
    }

    if (Event && (Event != Wnode))
        ExFreePoolWithTag(Event, TAG_WMI_PROVIDER);
}

static WORKER_THREAD_ROUTINE WmipEventWorker;

static
VOID
NTAPI
WmipEventWorker(
    _In_ PVOID Parameter)
{
    PWMIP_PENDING_EVENT Pending;
    PLIST_ENTRY Entry;

    UNREFERENCED_PARAMETER(Parameter);

    do
    {
        Entry = ExInterlockedRemoveHeadList(&PendingEventList, &PendingEventLock);
        ASSERT(Entry);

        Pending = CONTAINING_RECORD(Entry, WMIP_PENDING_EVENT, ListEntry);
        WmipProcessPendingEvent(Pending->Wnode);

        /* The driver allocated the event and doesn't care about it anymore */
        ExFreePool(Pending->Wnode);
        ExFreePoolWithTag(Pending, TAG_WMI_PROVIDER);
    } while (InterlockedDecrement(&PendingEventCount));
}

/**
 * @brief Hands an event over to the worker, which frees it.
 */
_IRQL_requires_max_(DISPATCH_LEVEL)
NTSTATUS
NTAPI
WmipAddPendingEvent(
    _In_ PWNODE_HEADER Wnode)
{
    PWMIP_PENDING_EVENT Pending;

    Pending = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Pending), TAG_WMI_PROVIDER);
    if (!Pending)
        return STATUS_INSUFFICIENT_RESOURCES;

    Pending->Wnode = Wnode;
    ExInterlockedInsertTailList(&PendingEventList, &Pending->ListEntry, &PendingEventLock);
    if (InterlockedIncrement(&PendingEventCount) == 1)
        ExQueueWorkItem(&EventWorkItem, DelayedWorkQueue);

    return STATUS_SUCCESS;
}

VOID
NTAPI
WmipInitializeEvents(VOID)
{
    KeInitializeSpinLock(&PendingEventLock);
    ExInitializeFastMutex(&ListenerLock);
    KeInitializeMutex(&EventControlMutex, 0);
    ExInitializeWorkItem(&EventWorkItem, WmipEventWorker, NULL);
}

/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Keeps track of the devices that provide WMI data
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#include <wmiioctl.h>
#include "wmip.h"

#define NDEBUG
#include <debug.h>

/* A spin lock because drivers look up their provider ID at DISPATCH_LEVEL */
static KSPIN_LOCK ProviderListLock;
static LIST_ENTRY ProviderList = { &ProviderList, &ProviderList };

static WORK_QUEUE_ITEM RefreshWorkItem;
static BOOLEAN IsRefreshQueued;

#ifdef _WIN64
static ULONG LastProviderId;
#endif

/**
 * @brief Finds the provider of a device. The caller must hold ProviderListLock.
 */
_Requires_lock_held_(ProviderListLock)
static
PWMIP_PROVIDER
WmipLookupProvider(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    PLIST_ENTRY Entry;

    for (Entry = ProviderList.Flink; Entry != &ProviderList; Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if ((Provider->DeviceObject == DeviceObject) && !Provider->IsDetached)
            return Provider;
    }

    return NULL;
}

/**
 * @brief Sends a WMI request to the device stack of a provider and waits for the answer.
 */
static
NTSTATUS
WmipCallProvider(
    _In_ PWMIP_PROVIDER Provider,
    _In_ UCHAR MinorFunction,
    _In_opt_ PVOID DataPath,
    _Inout_updates_bytes_(BufferSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG_PTR Information)
{
    IO_STACK_LOCATION Stack;

    *Information = 0;

    /* FIXME: Call the callback */
    if (Provider->IsCallback || Provider->IsBlocked)
        return STATUS_NOT_SUPPORTED;

    RtlZeroMemory(&Stack, sizeof(Stack));
    Stack.MajorFunction = IRP_MJ_SYSTEM_CONTROL;
    Stack.MinorFunction = MinorFunction;
    Stack.Parameters.WMI.ProviderId = (ULONG_PTR)Provider->DeviceObject;
    Stack.Parameters.WMI.DataPath = DataPath;
    Stack.Parameters.WMI.BufferSize = BufferSize;
    Stack.Parameters.WMI.Buffer = Buffer;

    return IopSynchronousCall(Provider->DeviceObject, &Stack, (PVOID*)Information);
}

/**
 * @brief Checks a counted string in the answer of a driver. No string at all is fine.
 */
static
BOOLEAN
WmipIsRegStringValid(
    _In_reads_bytes_(Size) PWMIREGINFOW RegInfo,
    _In_ ULONG Size,
    _In_ ULONG Offset)
{
    if (!Offset)
        return TRUE;

    if ((Offset % sizeof(WCHAR)) || (Offset > Size - sizeof(USHORT)))
        return FALSE;

    return *(PUSHORT)((PUCHAR)RegInfo + Offset) <= Size - sizeof(USHORT) - Offset;
}

/**
 * @brief Applies one checked answer to the data blocks of a provider.
 *
 * Only the refresh worker changes them, so the lock is just needed to swap the array.
 */
static
NTSTATUS
WmipMergeDataBlocks(
    _Inout_ PWMIP_PROVIDER Provider,
    _In_ PWMIREGINFOW RegInfo)
{
    PWMIP_DATA_BLOCK OldBlocks = Provider->DataBlocks;
    ULONG Count = Provider->DataBlockCount;
    PWMIP_DATA_BLOCK NewBlocks;
    PWMIREGGUIDW RegGuid;
    KIRQL OldIrql;
    ULONG i, j;

    if (!RegInfo->GuidCount)
        return STATUS_SUCCESS;

    NewBlocks = ExAllocatePoolWithTag(NonPagedPool,
                                      (Count + RegInfo->GuidCount) * sizeof(*NewBlocks),
                                      TAG_WMI_PROVIDER);
    if (!NewBlocks)
        return STATUS_INSUFFICIENT_RESOURCES;

    if (Count)
        RtlCopyMemory(NewBlocks, OldBlocks, Count * sizeof(*NewBlocks));

    for (i = 0; i < RegInfo->GuidCount; i++)
    {
        RegGuid = &RegInfo->WmiRegGuid[i];

        for (j = 0; j < Count; j++)
        {
            if (IsEqualGUID(&NewBlocks[j].Guid, &RegGuid->Guid))
                break;
        }

        if (RegGuid->Flags & WMIREG_FLAG_REMOVE_GUID)
        {
            if (j < Count)
                NewBlocks[j] = NewBlocks[--Count];
            continue;
        }

        /* Trace GUIDs hold no data, only their control GUID matters */
        if ((RegGuid->Flags & WMIREG_FLAG_TRACED_GUID) &&
            !(RegGuid->Flags & WMIREG_FLAG_TRACE_CONTROL_GUID))
        {
            continue;
        }

        NewBlocks[j].Guid = RegGuid->Guid;
        NewBlocks[j].Flags = RegGuid->Flags;
        NewBlocks[j].InstanceCount = RegGuid->InstanceCount;
        if (j == Count)
            Count++;
    }

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider->DataBlocks = NewBlocks;
    Provider->DataBlockCount = Count;
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (OldBlocks)
        ExFreePoolWithTag(OldBlocks, TAG_WMI_PROVIDER);

    return STATUS_SUCCESS;
}

/**
 * @brief Walks the chain of WMIREGINFO structures that a driver returned.
 *
 * With IRP_MN_REGINFO_EX the driver references each device it names, so drop that here.
 */
static
VOID
WmipParseRegInfo(
    _Inout_ PWMIP_PROVIDER Provider,
    _In_reads_bytes_(Size) PWMIREGINFOW RegInfo,
    _In_ ULONG Size,
    _In_ BOOLEAN HasReferences)
{
    PWMIREGGUIDW RegGuid;
    NTSTATUS Status;
    ULONG Next, i;

    while (Size >= sizeof(*RegInfo))
    {
        if ((RegInfo->BufferSize > Size) ||
            !WmipIsRegStringValid(RegInfo, Size, RegInfo->RegistryPath) ||
            !WmipIsRegStringValid(RegInfo, Size, RegInfo->MofResourceName) ||
            (RegInfo->GuidCount > (Size - sizeof(*RegInfo)) / sizeof(RegInfo->WmiRegGuid[0])))
        {
            DPRINT1("Device %p returned bad WMI data blocks\n", Provider->DeviceObject);
            break;
        }

        Status = WmipMergeDataBlocks(Provider, RegInfo);
        if (!NT_SUCCESS(Status))
            DPRINT1("Failed to store the WMI data blocks: 0x%lx\n", Status);

        for (i = 0; HasReferences && (i < RegInfo->GuidCount); i++)
        {
            RegGuid = &RegInfo->WmiRegGuid[i];
            if ((RegGuid->Flags & WMIREG_FLAG_INSTANCE_PDO) && RegGuid->Pdo)
                ObDereferenceObject((PVOID)RegGuid->Pdo);
        }

        Next = RegInfo->NextWmiRegInfo;
        if (!Next || (Next > Size) || (Next % sizeof(PVOID)))
            break;

        RegInfo = (PWMIREGINFOW)((PUCHAR)RegInfo + Next);
        Size -= Next;
    }
}

/**
 * @brief Asks a driver which data blocks it provides.
 */
static
VOID
WmipRefreshProvider(
    _Inout_ PWMIP_PROVIDER Provider,
    _In_ BOOLEAN IsUpdate)
{
    PVOID DataPath = UlongToPtr(IsUpdate ? WMIUPDATE : WMIREGISTER);
    ULONG BufferSize = WMIP_REG_INFO_SIZE;
    ULONG_PTR Information;
    PWMIREGINFOW RegInfo;
    UCHAR MinorFunction;
    ULONG SizeNeeded;
    NTSTATUS Status;

    for (;;)
    {
        RegInfo = ExAllocatePoolWithTag(NonPagedPool, BufferSize, TAG_WMI_PROVIDER);
        if (!RegInfo)
            return;

        /* Drivers for Windows 2000 only know the older request */
        MinorFunction = IRP_MN_REGINFO_EX;
        RtlZeroMemory(RegInfo, BufferSize);
        Status = WmipCallProvider(Provider,
                                  MinorFunction,
                                  DataPath,
                                  RegInfo,
                                  BufferSize,
                                  &Information);
        if (!NT_SUCCESS(Status) && (Status != STATUS_BUFFER_TOO_SMALL))
        {
            MinorFunction = IRP_MN_REGINFO;
            RtlZeroMemory(RegInfo, BufferSize);
            Status = WmipCallProvider(Provider,
                                      MinorFunction,
                                      DataPath,
                                      RegInfo,
                                      BufferSize,
                                      &Information);
        }

        if ((Status != STATUS_BUFFER_TOO_SMALL) &&
            (!NT_SUCCESS(Status) || (Information != sizeof(RegInfo->BufferSize))))
        {
            break;
        }

        /* The driver only returned how much room it needs */
        SizeNeeded = RegInfo->BufferSize;
        ExFreePoolWithTag(RegInfo, TAG_WMI_PROVIDER);
        if (SizeNeeded <= BufferSize)
            return;

        BufferSize = SizeNeeded;
    }

    if (NT_SUCCESS(Status))
    {
        WmipParseRegInfo(Provider,
                         RegInfo,
                         (ULONG)min(Information, BufferSize),
                         MinorFunction == IRP_MN_REGINFO_EX);
    }
    else
    {
        DPRINT("Device %p has no WMI data blocks: 0x%lx\n", Provider->DeviceObject, Status);
    }

    ExFreePoolWithTag(RegInfo, TAG_WMI_PROVIDER);
}

/**
 * @brief Picks a provider for the refresh worker, the caller releases its rundown protection.
 */
static
PWMIP_PROVIDER
WmipTakeStaleProvider(
    _Out_ PBOOLEAN IsUpdate)
{
    PWMIP_PROVIDER Provider = NULL;
    PLIST_ENTRY Entry;
    KIRQL OldIrql;

    *IsUpdate = FALSE;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    for (Entry = ProviderList.Flink; Entry != &ProviderList; Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if (Provider->IsStale && ExAcquireRundownProtection(&Provider->Rundown))
        {
            *IsUpdate = Provider->IsUpdate;
            Provider->IsStale = FALSE;
            Provider->IsUpdate = TRUE;
            break;
        }

        Provider = NULL;
    }

    if (!Provider)
        IsRefreshQueued = FALSE;
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return Provider;
}

static WORKER_THREAD_ROUTINE WmipRefreshWorker;

static
VOID
NTAPI
WmipRefreshWorker(
    _In_ PVOID Parameter)
{
    PWMIP_PROVIDER Provider;
    BOOLEAN IsUpdate;

    UNREFERENCED_PARAMETER(Parameter);

    while ((Provider = WmipTakeStaleProvider(&IsUpdate)))
    {
        WmipRefreshProvider(Provider, IsUpdate);
        ExReleaseRundownProtection(&Provider->Rundown);
    }
}

/**
 * @brief Has the worker ask a driver for its data blocks. The caller must hold ProviderListLock.
 *
 * This can't happen right away, drivers register before they are ready to answer.
 */
_Requires_lock_held_(ProviderListLock)
static
VOID
WmipQueueRefresh(
    _Inout_ PWMIP_PROVIDER Provider)
{
    Provider->IsStale = TRUE;
    if (IsRefreshQueued)
        return;

    IsRefreshQueued = TRUE;
    ExInitializeWorkItem(&RefreshWorkItem, WmipRefreshWorker, NULL);
    ExQueueWorkItem(&RefreshWorkItem, DelayedWorkQueue);
}

/**
 * @brief Adds a device to the list and references it until WmipDetachProvider.
 *
 * Callback providers pass a function instead of a device, so there is nothing to reference.
 */
NTSTATUS
NTAPI
WmipAttachProvider(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_ BOOLEAN IsCallback)
{
    PWMIP_PROVIDER Provider;
    BOOLEAN IsKnown;
    KIRQL OldIrql;

    Provider = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Provider), TAG_WMI_PROVIDER);
    if (!Provider)
        return STATUS_INSUFFICIENT_RESOURCES;

    RtlZeroMemory(Provider, sizeof(*Provider));
    Provider->DeviceObject = DeviceObject;
    Provider->IsCallback = IsCallback;
    ExInitializeRundownProtection(&Provider->Rundown);

    if (!IsCallback)
        ObReferenceObject(DeviceObject);

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    IsKnown = (WmipLookupProvider(DeviceObject) != NULL);
    if (!IsKnown)
    {
        /* 32-bit drivers use the device pointer as the ID */
#ifdef _WIN64
        Provider->ProviderId = ++LastProviderId;
#else
        Provider->ProviderId = (ULONG)DeviceObject;
#endif
        InsertTailList(&ProviderList, &Provider->ListEntry);
        WmipQueueRefresh(Provider);
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (!IsKnown)
        return STATUS_SUCCESS;

    if (!IsCallback)
        ObDereferenceObject(DeviceObject);

    ExFreePoolWithTag(Provider, TAG_WMI_PROVIDER);
    return STATUS_OBJECT_NAME_EXISTS;
}

/**
 * @brief Removes a device from the list, after waiting for the requests it still works on.
 */
NTSTATUS
NTAPI
WmipDetachProvider(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider = WmipLookupProvider(DeviceObject);
    if (Provider)
        Provider->IsDetached = TRUE;
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (!Provider)
        return STATUS_INVALID_PARAMETER;

    ExWaitForRundownProtectionRelease(&Provider->Rundown);

    /* A query that used this provider needed its list entry to get to the next one */
    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    RemoveEntryList(&Provider->ListEntry);
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (!Provider->IsCallback)
        ObDereferenceObject(DeviceObject);

    if (Provider->DataBlocks)
        ExFreePoolWithTag(Provider->DataBlocks, TAG_WMI_PROVIDER);

    ExFreePoolWithTag(Provider, TAG_WMI_PROVIDER);
    return STATUS_SUCCESS;
}

/**
 * @brief Marks a provider that is about to go away, it must not get new requests.
 */
NTSTATUS
NTAPI
WmipBlockProvider(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider = WmipLookupProvider(DeviceObject);
    if (Provider)
        Provider->IsBlocked = TRUE;
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return Provider ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

/**
 * @brief Handles a provider whose data blocks have changed.
 */
NTSTATUS
NTAPI
WmipUpdateProvider(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider = WmipLookupProvider(DeviceObject);
    if (Provider)
        WmipQueueRefresh(Provider);
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return Provider ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

/**
 * @brief Finds a data block of a provider that can be queried.
 */
static
PWMIP_DATA_BLOCK
WmipFindDataBlock(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid)
{
    PWMIP_DATA_BLOCK DataBlock;
    ULONG i;

    for (i = 0; i < Provider->DataBlockCount; i++)
    {
        DataBlock = &Provider->DataBlocks[i];
        if (IsEqualGUID(&DataBlock->Guid, Guid) && !(DataBlock->Flags & WMIP_FLAGS_WITHOUT_DATA))
            return DataBlock;
    }

    return NULL;
}

/**
 * @brief Tells if a driver answers queries for a data block. Event GUIDs hold no data.
 */
BOOLEAN
NTAPI
WmipIsDataBlockProvided(
    _In_ LPCGUID Guid)
{
    PWMIP_PROVIDER Provider;
    BOOLEAN IsProvided = FALSE;
    PLIST_ENTRY Entry;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    for (Entry = ProviderList.Flink;
         !IsProvided && (Entry != &ProviderList);
         Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        IsProvided = !Provider->IsDetached && WmipFindDataBlock(Provider, Guid);
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return IsProvided;
}

/**
 * @brief Moves on to the next provider of a data block and lets go of the current one.
 */
static
PWMIP_PROVIDER
WmipNextProvider(
    _In_ LPCGUID Guid,
    _In_opt_ PWMIP_PROVIDER Current)
{
    PWMIP_PROVIDER Provider = NULL;
    PLIST_ENTRY Entry;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    for (Entry = Current ? Current->ListEntry.Flink : ProviderList.Flink;
         Entry != &ProviderList;
         Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if (WmipFindDataBlock(Provider, Guid) && ExAcquireRundownProtection(&Provider->Rundown))
            break;

        Provider = NULL;
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (Current)
        ExReleaseRundownProtection(&Current->Rundown);

    return Provider;
}

/**
 * @brief Has one driver fill in a data block.
 *
 * @return The number of bytes the node takes or would take if there was room, 0 without data.
 * WNODE_FLAG_TOO_SMALL is set when the node isn't complete.
 */
static
ULONG
WmipReadProvider(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid,
    _Out_writes_bytes_(BufferSize) PWNODE_ALL_DATA Wnode,
    _In_ ULONG BufferSize)
{
    ULONG_PTR Information;
    ULONG SizeNeeded;
    NTSTATUS Status;

    RtlZeroMemory(Wnode, BufferSize);
    Wnode->WnodeHeader.BufferSize = sizeof(Wnode->WnodeHeader);
    Wnode->WnodeHeader.ProviderId = Provider->ProviderId;
    Wnode->WnodeHeader.Guid = *Guid;
    Wnode->WnodeHeader.Flags = WNODE_FLAG_ALL_DATA;

    Status = WmipCallProvider(Provider,
                              IRP_MN_QUERY_ALL_DATA,
                              &Wnode->WnodeHeader.Guid,
                              Wnode,
                              BufferSize,
                              &Information);
    if (!NT_SUCCESS(Status))
    {
        DPRINT("Device %p failed the query: 0x%lx\n", Provider->DeviceObject, Status);
        return 0;
    }

    if (Wnode->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL)
    {
        SizeNeeded = ((PWNODE_TOO_SMALL)Wnode)->SizeNeeded;
        return (SizeNeeded > BufferSize) ? SizeNeeded : 0;
    }

    /* User mode gets to see all of this, so don't trust the size */
    SizeNeeded = Wnode->WnodeHeader.BufferSize;
    if (!Wnode->InstanceCount ||
        (SizeNeeded < FIELD_OFFSET(WNODE_ALL_DATA, OffsetInstanceDataAndLength)) ||
        (SizeNeeded > BufferSize))
    {
        return 0;
    }

    return SizeNeeded;
}

/**
 * @brief Collects a data block from all of its providers, as a chain of WNODE_ALL_DATA.
 *
 * @return STATUS_BUFFER_TOO_SMALL with the size to retry with if they don't all fit.
 */
NTSTATUS
NTAPI
WmipQueryProviders(
    _In_ LPCGUID Guid,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_to_opt_(*BufferSize, *BufferSize) PVOID Buffer)
{
    ULONG64 Scratch[WMIP_MIN_ALL_DATA_SIZE / sizeof(ULONG64)];
    ULONG Room = Buffer ? *BufferSize : 0;
    ULONG TotalSize = 0, NodeSize, NodeRoom;
    PWNODE_ALL_DATA Wnode, LastWnode = NULL;
    BOOLEAN IsScratch = FALSE, IsShort = FALSE;
    PWMIP_PROVIDER Provider = NULL;
    NTSTATUS Status = STATUS_WMI_GUID_DISCONNECTED;

    while ((Provider = WmipNextProvider(Guid, Provider)))
    {
        /* This is what remains if none of them has data */
        Status = STATUS_WMI_GUID_NOT_FOUND;

        /* Without room, the other providers still have to say how much they need */
        if (IsShort || (Room < WMIP_MIN_ALL_DATA_SIZE))
            IsScratch = TRUE;

        if (IsScratch)
        {
            Wnode = (PWNODE_ALL_DATA)Scratch;
            NodeRoom = sizeof(Scratch);
        }
        else
        {
            Wnode = (PWNODE_ALL_DATA)((PUCHAR)Buffer + TotalSize);
            NodeRoom = Room;
        }

        NodeSize = WmipReadProvider(Provider, Guid, Wnode, NodeRoom);
        if (!NodeSize)
            continue;

        NodeSize = ALIGN_UP_BY(max(NodeSize, WMIP_MIN_ALL_DATA_SIZE), sizeof(ULONG64));
        if (!NodeSize || (TotalSize + NodeSize < TotalSize))
        {
            ExReleaseRundownProtection(&Provider->Rundown);
            return STATUS_INTEGER_OVERFLOW;
        }
        TotalSize += NodeSize;

        if (IsScratch || (Wnode->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL) || (NodeSize > Room))
        {
            IsShort = TRUE;
            continue;
        }

        if (LastWnode)
            LastWnode->WnodeHeader.Linkage = (ULONG)((PUCHAR)Wnode - (PUCHAR)LastWnode);

        Wnode->WnodeHeader.Linkage = 0;
        LastWnode = Wnode;
        Room -= NodeSize;
    }

    if (!TotalSize)
        return Status;

    /* The data can change between two calls, but the size to retry with has to grow */
    if (IsShort && (TotalSize <= *BufferSize))
        TotalSize = *BufferSize + WMIP_MIN_ALL_DATA_SIZE;

    *BufferSize = TotalSize;
    return IsShort ? STATUS_BUFFER_TOO_SMALL : STATUS_SUCCESS;
}

#ifdef _WIN64
/*
 * @implemented
 */
ULONG
NTAPI
IoWMIDeviceObjectToProviderId(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    ULONG ProviderId = 0;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider = WmipLookupProvider(DeviceObject);
    if (Provider)
        ProviderId = Provider->ProviderId;
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return ProviderId;
}
#endif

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
#include "trace.h"

#define NDEBUG
#include <debug.h>

/* A spin lock because drivers look up their provider ID at DISPATCH_LEVEL */
static KSPIN_LOCK ProviderListLock;
static LIST_ENTRY ProviderList = { &ProviderList, &ProviderList };

static WORK_QUEUE_ITEM RefreshWorkItem;
static BOOLEAN IsRefreshQueued;
static KEVENT RefreshDoneEvent;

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
    PWMIP_PROVIDER_CALLBACK Callback;
    IO_STACK_LOCATION Stack;
    ULONG ReturnSize = 0;
    NTSTATUS Status;

    *Information = 0;

    if (Provider->IsBlocked)
        return STATUS_NOT_SUPPORTED;

    if (Provider->IsCallback)
    {
        Callback = (PWMIP_PROVIDER_CALLBACK)(ULONG_PTR)Provider->DeviceObject;
        Status = Callback(MinorFunction,
                          DataPath,
                          BufferSize,
                          Buffer,
                          Provider->DeviceObject,
                          &ReturnSize);
        *Information = ReturnSize;
        return Status;
    }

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
 * @brief Finds a data block of a provider, unless it has one of the ignored flags.
 */
static
PWMIP_DATA_BLOCK
WmipFindDataBlock(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid,
    _In_ ULONG IgnoredFlags)
{
    PWMIP_DATA_BLOCK DataBlock;
    ULONG i;

    for (i = 0; i < Provider->DataBlockCount; i++)
    {
        DataBlock = &Provider->DataBlocks[i];
        if (IsEqualGUID(&DataBlock->Guid, Guid) && !(DataBlock->Flags & IgnoredFlags))
            return DataBlock;
    }

    return NULL;
}

/**
 * @brief Has a driver turn its events or its collection on or off, if it hasn't done so yet.
 *
 * Drivers only collect on request if the data block is marked as expensive.
 *
 * The caller holds the event control lock.
 */
static
VOID
WmipControlProvider(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid,
    _In_ BOOLEAN IsCollection,
    _In_ BOOLEAN Enable)
{
    PWMIP_DATA_BLOCK DataBlock;
    WNODE_HEADER Wnode = { 0 };
    ULONG_PTR Information;
    BOOLEAN HasChanged = FALSE;
    PBOOLEAN IsEnabled;
    UCHAR MinorFunction;

    ExAcquireFastMutex(&Provider->DataBlocksLock);
    DataBlock = WmipFindDataBlock(Provider, Guid, WMIP_FLAGS_WITHOUT_EVENTS);
    if (DataBlock && (!IsCollection || (DataBlock->Flags & WMIREG_FLAG_EXPENSIVE)))
    {
        IsEnabled = IsCollection ? &DataBlock->IsCollecting : &DataBlock->HasEventsOn;
        HasChanged = (*IsEnabled != Enable);
        *IsEnabled = Enable;
    }
    ExReleaseFastMutex(&Provider->DataBlocksLock);

    if (!HasChanged)
        return;

    if (IsCollection)
        MinorFunction = Enable ? IRP_MN_ENABLE_COLLECTION : IRP_MN_DISABLE_COLLECTION;
    else
        MinorFunction = Enable ? IRP_MN_ENABLE_EVENTS : IRP_MN_DISABLE_EVENTS;

    /* Drivers may still answer and send events if they fail this, so the status doesn't matter */
    Wnode.BufferSize = sizeof(Wnode);
    Wnode.ProviderId = Provider->ProviderId;
    Wnode.Guid = *Guid;
    WmipCallProvider(Provider,
                     MinorFunction,
                     &Wnode.Guid,
                     &Wnode,
                     sizeof(Wnode),
                     &Information);
}

/**
 * @brief Tells a driver which session wants its events, or that none does anymore.
 */
static
VOID
WmipControlTraceProvider(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid,
    _In_ TRACEHANDLE TraceHandle,
    _In_ BOOLEAN Enable)
{
    PWMIP_DATA_BLOCK DataBlock;
    WNODE_HEADER Wnode = { 0 };
    ULONG_PTR Information;
    BOOLEAN IsTraceProvider;

    ExAcquireFastMutex(&Provider->DataBlocksLock);
    DataBlock = WmipFindDataBlock(Provider, Guid, 0);
    IsTraceProvider = DataBlock && (DataBlock->Flags & WMIREG_FLAG_TRACE_CONTROL_GUID);
    ExReleaseFastMutex(&Provider->DataBlocksLock);

    if (!IsTraceProvider)
        return;

    Wnode.BufferSize = sizeof(Wnode);
    Wnode.ProviderId = Provider->ProviderId;
    Wnode.HistoricalContext = TraceHandle;
    Wnode.Guid = *Guid;
    Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    WmipCallProvider(Provider,
                     Enable ? IRP_MN_ENABLE_EVENTS : IRP_MN_DISABLE_EVENTS,
                     &Wnode.Guid,
                     &Wnode,
                     sizeof(Wnode),
                     &Information);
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
 * @brief Reads a checked string from the answer of a driver, some of them count the terminator.
 */
static
VOID
WmipReadRegString(
    _In_ PWMIREGINFOW RegInfo,
    _In_ ULONG Offset,
    _Out_ PUNICODE_STRING String)
{
    PUSHORT Counted = (PUSHORT)((PUCHAR)RegInfo + Offset);

    String->Buffer = (PWCH)(Counted + 1);
    String->MaximumLength = *Counted;
    String->Length = (USHORT)(wcsnlen(String->Buffer, *Counted / sizeof(WCHAR)) * sizeof(WCHAR));
}

/**
 * @brief Frees data blocks, except for the names that another array still uses.
 */
static
VOID
WmipFreeDataBlocks(
    _In_opt_ PWMIP_DATA_BLOCK DataBlocks,
    _In_ ULONG Count,
    _In_opt_ PWMIP_DATA_BLOCK KeptBlocks,
    _In_ ULONG KeptCount)
{
    ULONG i, j;

    if (!DataBlocks)
        return;

    for (i = 0; i < Count; i++)
    {
        for (j = 0; j < KeptCount; j++)
        {
            if (KeptBlocks[j].Names == DataBlocks[i].Names)
                break;
        }

        if ((j == KeptCount) && DataBlocks[i].Names)
            ExFreePoolWithTag(DataBlocks[i].Names, TAG_WMI_PROVIDER);
    }

    ExFreePoolWithTag(DataBlocks, TAG_WMI_PROVIDER);
}

/**
 * @brief Checks the names that other providers use for the same data block.
 *
 * @param[out] NextIndex
 * If present, Name is a base name and this gets the first index that is still free for it.
 *
 * @return TRUE if another provider has an instance with this exact name.
 */
static
BOOLEAN
WmipIsNameTaken(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid,
    _In_ PCUNICODE_STRING Name,
    _Out_opt_ PULONG NextIndex)
{
    PWMIP_DATA_BLOCK DataBlock;
    BOOLEAN IsTaken = FALSE;
    PWMIP_PROVIDER Other;
    PLIST_ENTRY Entry;
    PUSHORT Counted;
    KIRQL OldIrql;
    ULONG i, j;

    if (NextIndex)
        *NextIndex = 0;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    for (Entry = ProviderList.Flink; Entry != &ProviderList; Entry = Entry->Flink)
    {
        Other = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if ((Other == Provider) || Other->IsDetached)
            continue;

        for (i = 0; i < Other->DataBlockCount; i++)
        {
            DataBlock = &Other->DataBlocks[i];
            if (!DataBlock->Names || !IsEqualGUID(&DataBlock->Guid, Guid))
                continue;

            Counted = DataBlock->Names;
            if (NextIndex)
            {
                if ((DataBlock->BaseNameLength == Name->Length) &&
                    RtlEqualMemory(Counted + 1, Name->Buffer, Name->Length))
                {
                    *NextIndex = max(*NextIndex, DataBlock->BaseIndex + DataBlock->InstanceCount);
                }
                continue;
            }

            for (j = 0; !IsTaken && (j < DataBlock->InstanceCount); j++)
            {
                IsTaken = (*Counted == Name->Length + sizeof(UNICODE_NULL)) &&
                          RtlEqualMemory(Counted + 1, Name->Buffer, Name->Length);
                Counted += 1 + *Counted / sizeof(WCHAR);
            }
        }
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return IsTaken;
}

/**
 * @brief Names each instance with the base name of the driver or device and a number.
 */
static
NTSTATUS
WmipNameFromBase(
    _In_ PWMIP_PROVIDER Provider,
    _Inout_ PWMIP_DATA_BLOCK DataBlock,
    _In_ PCUNICODE_STRING BaseName)
{
    ULONG EntrySize = sizeof(USHORT) + BaseName->Length + WMIP_NAME_SUFFIX_LENGTH * sizeof(WCHAR);
    UNICODE_STRING Number;
    PUSHORT Counted;
    ULONG i;

    if ((EntrySize > MAXUSHORT) || (DataBlock->InstanceCount > MAXLONG / EntrySize))
        return STATUS_INVALID_PARAMETER;

    DataBlock->Names = ExAllocatePoolWithTag(NonPagedPool,
                                             DataBlock->InstanceCount * EntrySize,
                                             TAG_WMI_PROVIDER);
    if (!DataBlock->Names)
        return STATUS_INSUFFICIENT_RESOURCES;

    WmipIsNameTaken(Provider, &DataBlock->Guid, BaseName, &DataBlock->BaseIndex);
    DataBlock->BaseNameLength = BaseName->Length;

    Counted = DataBlock->Names;
    for (i = 0; i < DataBlock->InstanceCount; i++)
    {
        RtlCopyMemory(Counted + 1, BaseName->Buffer, BaseName->Length);

        Number.Buffer = (PWCH)(Counted + 1) + BaseName->Length / sizeof(WCHAR);
        Number.Length = 0;
        Number.MaximumLength = WMIP_NAME_SUFFIX_LENGTH * sizeof(WCHAR);
        RtlIntegerToUnicodeString(DataBlock->BaseIndex + i, 10, &Number);
        Number.Buffer[Number.Length / sizeof(WCHAR)] = UNICODE_NULL;

        *Counted = BaseName->Length + Number.Length + sizeof(UNICODE_NULL);
        Counted += 1 + *Counted / sizeof(WCHAR);
    }

    DataBlock->NamesSize = (ULONG)((PUCHAR)Counted - (PUCHAR)DataBlock->Names);
    return STATUS_SUCCESS;
}

/**
 * @brief Takes the instance names from a list, with a letter added to those that are taken.
 */
static
NTSTATUS
WmipNameFromList(
    _In_ PWMIP_PROVIDER Provider,
    _Inout_ PWMIP_DATA_BLOCK DataBlock,
    _In_ PWMIREGINFOW RegInfo,
    _In_ ULONG RegInfoSize,
    _In_ ULONG Offset)
{
    ULONG NamesSize = 0, NameOffset = Offset;
    UNICODE_STRING Name;
    ULONG i, Suffix;
    PUSHORT Counted;

    for (i = 0; i < DataBlock->InstanceCount; i++)
    {
        if (!NameOffset || !WmipIsRegStringValid(RegInfo, RegInfoSize, NameOffset))
            return STATUS_INVALID_PARAMETER;

        WmipReadRegString(RegInfo, NameOffset, &Name);
        if (Name.Length > MAXUSHORT - WMIP_NAME_SUFFIX_LENGTH * sizeof(WCHAR))
            return STATUS_INVALID_PARAMETER;

        NamesSize += sizeof(USHORT) + Name.Length + WMIP_NAME_SUFFIX_LENGTH * sizeof(WCHAR);
        NameOffset += sizeof(USHORT) + (Name.MaximumLength & ~1);
    }

    DataBlock->Names = ExAllocatePoolWithTag(NonPagedPool, NamesSize, TAG_WMI_PROVIDER);
    if (!DataBlock->Names)
        return STATUS_INSUFFICIENT_RESOURCES;

    Counted = DataBlock->Names;
    for (i = 0; i < DataBlock->InstanceCount; i++)
    {
        WmipReadRegString(RegInfo, Offset, &Name);
        Offset += sizeof(USHORT) + (Name.MaximumLength & ~1);

        RtlCopyMemory(Counted + 1, Name.Buffer, Name.Length);
        Name.Buffer = (PWCH)(Counted + 1);

        /* Goes from A to Z, then on to the next letter */
        Suffix = 0;
        while (WmipIsNameTaken(Provider, &DataBlock->Guid, &Name, NULL))
        {
            if (!(Suffix % 26))
            {
                if (Suffix / 26 == WMIP_NAME_SUFFIX_LENGTH - 1)
                    return STATUS_INSUFFICIENT_RESOURCES;

                Name.Length += sizeof(WCHAR);
            }

            Name.Buffer[Name.Length / sizeof(WCHAR) - 1] = (WCHAR)(L'A' + Suffix % 26);
            Suffix++;
        }

        Name.Buffer[Name.Length / sizeof(WCHAR)] = UNICODE_NULL;
        *Counted = Name.Length + sizeof(UNICODE_NULL);
        Counted += 1 + *Counted / sizeof(WCHAR);
    }

    DataBlock->NamesSize = (ULONG)((PUCHAR)Counted - (PUCHAR)DataBlock->Names);
    return STATUS_SUCCESS;
}

/**
 * @brief Names the instances of a data block. Drivers without static names do it themselves.
 */
static
NTSTATUS
WmipNameInstances(
    _In_ PWMIP_PROVIDER Provider,
    _Inout_ PWMIP_DATA_BLOCK DataBlock,
    _In_ PWMIREGINFOW RegInfo,
    _In_ ULONG RegInfoSize,
    _In_ PWMIREGGUIDW RegGuid)
{
    UNICODE_STRING BaseName, DeviceName;
    PDEVICE_NODE DeviceNode;
    NTSTATUS Status;

    if (!DataBlock->InstanceCount)
        return STATUS_SUCCESS;

    if (RegGuid->Flags & WMIREG_FLAG_INSTANCE_PDO)
    {
        DeviceNode = RegGuid->Pdo ? IopGetDeviceNode((PDEVICE_OBJECT)RegGuid->Pdo) : NULL;
        if (!DeviceNode || !DeviceNode->InstancePath.Length)
            return STATUS_SUCCESS;

        /* The number follows an underscore */
        DeviceName.Length = 0;
        DeviceName.MaximumLength = DeviceNode->InstancePath.Length + sizeof(L"_");
        DeviceName.Buffer = ExAllocatePoolWithTag(PagedPool,
                                                  DeviceName.MaximumLength,
                                                  TAG_WMI_PROVIDER);
        if (!DeviceName.Buffer)
            return STATUS_INSUFFICIENT_RESOURCES;

        RtlCopyUnicodeString(&DeviceName, &DeviceNode->InstancePath);
        RtlAppendUnicodeToString(&DeviceName, L"_");
        Status = WmipNameFromBase(Provider, DataBlock, &DeviceName);
        ExFreePoolWithTag(DeviceName.Buffer, TAG_WMI_PROVIDER);
        return Status;
    }

    if (RegGuid->Flags & WMIREG_FLAG_INSTANCE_LIST)
    {
        return WmipNameFromList(Provider,
                                DataBlock,
                                RegInfo,
                                RegInfoSize,
                                RegGuid->InstanceNameList);
    }

    if (RegGuid->Flags & WMIREG_FLAG_INSTANCE_BASENAME)
    {
        if (!RegGuid->BaseNameOffset ||
            !WmipIsRegStringValid(RegInfo, RegInfoSize, RegGuid->BaseNameOffset))
        {
            return STATUS_INVALID_PARAMETER;
        }

        WmipReadRegString(RegInfo, RegGuid->BaseNameOffset, &BaseName);
        return WmipNameFromBase(Provider, DataBlock, &BaseName);
    }

    return STATUS_SUCCESS;
}

/* The data of a registration change event */
typedef struct _WMIP_REGISTRATION_CHANGE
{
    ULONG Change;
    ULONG GuidCount;
    GUID Guids[1];
} WMIP_REGISTRATION_CHANGE, *PWMIP_REGISTRATION_CHANGE;

/**
 * @brief Compares a data block with the one that has the same GUID in another list.
 */
static
BOOLEAN
WmipIsChangeOf(
    _In_ ULONG Change,
    _In_ PWMIP_DATA_BLOCK DataBlock,
    _In_reads_(OtherCount) PWMIP_DATA_BLOCK OtherBlocks,
    _In_ ULONG OtherCount)
{
    PWMIP_DATA_BLOCK Other;
    ULONG i;

    for (i = 0; i < OtherCount; i++)
    {
        Other = &OtherBlocks[i];
        if (!IsEqualGUID(&Other->Guid, &DataBlock->Guid))
            continue;

        if (Change != WMIP_CHANGE_UPDATED)
            return FALSE;

        return (Other->Flags != DataBlock->Flags) ||
               (Other->InstanceCount != DataBlock->InstanceCount) ||
               (Other->NamesSize != DataBlock->NamesSize) ||
               (DataBlock->Names &&
                !RtlEqualMemory(Other->Names, DataBlock->Names, DataBlock->NamesSize));
    }

    return Change != WMIP_CHANGE_UPDATED;
}

/**
 * @brief Raises an event for the data blocks that are only in the first list, or that differ.
 */
static
VOID
WmipReportChange(
    _In_ ULONG Change,
    _In_reads_(Count) PWMIP_DATA_BLOCK Blocks,
    _In_ ULONG Count,
    _In_reads_(OtherCount) PWMIP_DATA_BLOCK OtherBlocks,
    _In_ ULONG OtherCount)
{
    static const GUID ChangeGuid =
        { 0xb48d49a1, 0xe777, 0x11d0, { 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
    static const WCHAR InstanceName[] = L"REGUPDATEINFO";
    PWMIP_REGISTRATION_CHANGE Data;
    PWNODE_SINGLE_INSTANCE Wnode;
    ULONG NameOffset, DataOffset, Size, i;
    ULONG ChangeCount = 0;
    PUSHORT Counted;

    for (i = 0; i < Count; i++)
    {
        if (WmipIsChangeOf(Change, &Blocks[i], OtherBlocks, OtherCount))
            ChangeCount++;
    }

    if (!ChangeCount)
        return;

    NameOffset = sizeof(*Wnode);
    DataOffset = ALIGN_UP_BY(NameOffset + sizeof(USHORT) + sizeof(InstanceName), sizeof(ULONG64));
    Size = DataOffset + FIELD_OFFSET(WMIP_REGISTRATION_CHANGE, Guids[ChangeCount]);

    /* The event worker frees it */
    Wnode = ExAllocatePoolWithTag(NonPagedPool, Size, TAG_WMI_PROVIDER);
    if (!Wnode)
        return;

    RtlZeroMemory(Wnode, Size);
    Wnode->WnodeHeader.BufferSize = Size;
    Wnode->WnodeHeader.Guid = ChangeGuid;
    Wnode->WnodeHeader.Flags = WNODE_FLAG_SINGLE_INSTANCE | WNODE_FLAG_EVENT_ITEM;
    KeQuerySystemTime(&Wnode->WnodeHeader.TimeStamp);
    Wnode->OffsetInstanceName = NameOffset;
    Wnode->DataBlockOffset = DataOffset;
    Wnode->SizeDataBlock = Size - DataOffset;

    /* The length of the name includes the terminator, like on Windows */
    Counted = (PUSHORT)((PUCHAR)Wnode + NameOffset);
    *Counted = sizeof(InstanceName);
    RtlCopyMemory(Counted + 1, InstanceName, sizeof(InstanceName));

    Data = (PWMIP_REGISTRATION_CHANGE)((PUCHAR)Wnode + DataOffset);
    Data->Change = Change;
    for (i = 0; i < Count; i++)
    {
        if (WmipIsChangeOf(Change, &Blocks[i], OtherBlocks, OtherCount))
            Data->Guids[Data->GuidCount++] = Blocks[i].Guid;
    }

    if (!NT_SUCCESS(WmipAddPendingEvent(&Wnode->WnodeHeader)))
        ExFreePoolWithTag(Wnode, TAG_WMI_PROVIDER);
}

/**
 * @brief Applies one checked answer to the data blocks of a provider.
 *
 * Only the refresh worker changes them, so the locks are just needed to swap the array. The caller
 * holds the event control lock, because the array also remembers what is turned on.
 */
static
NTSTATUS
WmipMergeDataBlocks(
    _Inout_ PWMIP_PROVIDER Provider,
    _In_ PWMIREGINFOW RegInfo,
    _In_ ULONG RegInfoSize)
{
    PWMIP_DATA_BLOCK OldBlocks = Provider->DataBlocks;
    ULONG OldCount = Provider->DataBlockCount;
    ULONG Count = OldCount;
    PWMIP_DATA_BLOCK NewBlocks;
    WMIP_DATA_BLOCK DataBlock;
    PWMIREGGUIDW RegGuid;
    NTSTATUS Status;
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

        /* A driver that lists the same GUID twice would only confuse the queries */
        if ((j < Count) && ((j >= OldCount) || (NewBlocks[j].Names != OldBlocks[j].Names)))
            continue;

        if (RegGuid->Flags & WMIREG_FLAG_REMOVE_GUID)
        {
            if (j < Count)
            {
                NewBlocks[j].Flags = WMIREG_FLAG_REMOVE_GUID;
                NewBlocks[j].Names = NULL;
            }
            continue;
        }

        /* Trace GUIDs hold no data, only their control GUID matters */
        if ((RegGuid->Flags & WMIREG_FLAG_TRACED_GUID) &&
            !(RegGuid->Flags & WMIREG_FLAG_TRACE_CONTROL_GUID))
        {
            continue;
        }

        RtlZeroMemory(&DataBlock, sizeof(DataBlock));
        DataBlock.Guid = RegGuid->Guid;
        DataBlock.Flags = RegGuid->Flags;
        DataBlock.InstanceCount = RegGuid->InstanceCount;
        if (j < Count)
        {
            DataBlock.HasEventsOn = NewBlocks[j].HasEventsOn;
            DataBlock.IsCollecting = NewBlocks[j].IsCollecting;
        }

        Status = WmipNameInstances(Provider, &DataBlock, RegInfo, RegInfoSize, RegGuid);
        if (!NT_SUCCESS(Status))
        {
            if (DataBlock.Names)
                ExFreePoolWithTag(DataBlock.Names, TAG_WMI_PROVIDER);

            WmipFreeDataBlocks(NewBlocks, Count, OldBlocks, OldCount);
            return Status;
        }

        NewBlocks[j] = DataBlock;
        if (j == Count)
            Count++;
    }

    for (i = 0; i < Count;)
    {
        if (NewBlocks[i].Flags & WMIREG_FLAG_REMOVE_GUID)
            NewBlocks[i] = NewBlocks[--Count];
        else
            i++;
    }

    ExAcquireFastMutex(&Provider->DataBlocksLock);
    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider->DataBlocks = NewBlocks;
    Provider->DataBlockCount = Count;
    KeReleaseSpinLock(&ProviderListLock, OldIrql);
    ExReleaseFastMutex(&Provider->DataBlocksLock);

    WmipReportChange(WMIP_CHANGE_REMOVED, OldBlocks, OldCount, NewBlocks, Count);
    WmipReportChange(WMIP_CHANGE_UPDATED, NewBlocks, Count, OldBlocks, OldCount);
    WmipReportChange(WMIP_CHANGE_ADDED, NewBlocks, Count, OldBlocks, OldCount);

    WmipFreeDataBlocks(OldBlocks, OldCount, NewBlocks, Count);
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
    UNICODE_STRING RegistryPath, ResourceName;
    PWMIREGGUIDW RegGuid;
    TRACEHANDLE TraceHandle;
    LPCGUID Guid;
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

        WmipLockEventControl();

        Status = WmipMergeDataBlocks(Provider, RegInfo, Size);
        if (!NT_SUCCESS(Status))
            DPRINT1("Failed to store the WMI data blocks: 0x%lx\n", Status);

        /* Somebody may already wait for the events or have the data block open */
        for (i = 0; i < RegInfo->GuidCount; i++)
        {
            Guid = &RegInfo->WmiRegGuid[i].Guid;
            if (WmipHasListener(Guid, FALSE))
                WmipControlProvider(Provider, Guid, FALSE, TRUE);
            if (WmipHasListener(Guid, TRUE))
                WmipControlProvider(Provider, Guid, TRUE, TRUE);

            TraceHandle = WmipGetProviderTraceHandle(Guid);
            if (TraceHandle)
                WmipControlTraceProvider(Provider, Guid, TraceHandle, TRUE);
        }

        WmipUnlockEventControl();

        if (RegInfo->RegistryPath && RegInfo->MofResourceName)
        {
            WmipReadRegString(RegInfo, RegInfo->RegistryPath, &RegistryPath);
            WmipReadRegString(RegInfo, RegInfo->MofResourceName, &ResourceName);
            WmipAddMofSource(Provider, &RegistryPath, &ResourceName);
        }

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
NTSTATUS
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
            return STATUS_INSUFFICIENT_RESOURCES;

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
            return STATUS_UNSUCCESSFUL;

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
    return Status;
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
    {
        IsRefreshQueued = FALSE;
        KeSetEvent(&RefreshDoneEvent, IO_NO_INCREMENT, FALSE);
    }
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
    KeClearEvent(&RefreshDoneEvent);
    ExInitializeWorkItem(&RefreshWorkItem, WmipRefreshWorker, NULL);
    ExQueueWorkItem(&RefreshWorkItem, DelayedWorkQueue);
}

VOID
NTAPI
WmipInitializeProviders(VOID)
{
    KeInitializeEvent(&RefreshDoneEvent, NotificationEvent, TRUE);
}

/**
 * @brief Waits until all providers that have registered so far were asked for their data blocks.
 */
VOID
NTAPI
WmipWaitForProviders(VOID)
{
    KeWaitForSingleObject(&RefreshDoneEvent, Executive, KernelMode, FALSE, NULL);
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
    NTSTATUS Status;
    BOOLEAN IsKnown;
    KIRQL OldIrql;

    Provider = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Provider), TAG_WMI_PROVIDER);
    if (!Provider)
        return STATUS_INSUFFICIENT_RESOURCES;

    RtlZeroMemory(Provider, sizeof(*Provider));
    Provider->DeviceObject = DeviceObject;
    Provider->IsCallback = IsCallback;
    ExInitializeRundownProtection(&Provider->Rundown);
    ExInitializeFastMutex(&Provider->DataBlocksLock);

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
        if (IsCallback)
        {
            ExAcquireRundownProtection(&Provider->Rundown);
            Provider->IsUpdate = TRUE;
        }
        else
        {
            WmipQueueRefresh(Provider);
        }
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (IsKnown)
    {
        if (!IsCallback)
            ObDereferenceObject(DeviceObject);

        ExFreePoolWithTag(Provider, TAG_WMI_PROVIDER);
        return STATUS_OBJECT_NAME_EXISTS;
    }

    if (!IsCallback)
        return STATUS_SUCCESS;

    /* A callback is ready right away, so its answer decides about the registration */
    Status = WmipRefreshProvider(Provider, FALSE);
    ExReleaseRundownProtection(&Provider->Rundown);
    if (!NT_SUCCESS(Status))
        WmipDetachProvider(DeviceObject);

    return Status;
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

    WmipRemoveMofSources(Provider);
    WmipReportChange(WMIP_CHANGE_REMOVED, Provider->DataBlocks, Provider->DataBlockCount, NULL, 0);
    WmipFreeDataBlocks(Provider->DataBlocks, Provider->DataBlockCount, NULL, 0);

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
 * @brief Tells if a driver has a data block that carries none of the ignored flags.
 */
BOOLEAN
NTAPI
WmipIsDataBlockProvided(
    _In_ LPCGUID Guid,
    _In_ ULONG IgnoredFlags)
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
        IsProvided = !Provider->IsDetached && WmipFindDataBlock(Provider, Guid, IgnoredFlags);
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return IsProvided;
}

/**
 * @brief Tells if one of the drivers that have a data block says it is slow to collect.
 */
BOOLEAN
NTAPI
WmipIsDataBlockExpensive(
    _In_ LPCGUID Guid)
{
    BOOLEAN IsExpensive = FALSE;
    PWMIP_DATA_BLOCK DataBlock;
    PWMIP_PROVIDER Provider;
    PLIST_ENTRY Entry;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    for (Entry = ProviderList.Flink;
         !IsExpensive && (Entry != &ProviderList);
         Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if (Provider->IsDetached)
            continue;

        DataBlock = WmipFindDataBlock(Provider, Guid, 0);
        IsExpensive = DataBlock && (DataBlock->Flags & WMIREG_FLAG_EXPENSIVE);
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return IsExpensive;
}

/**
 * @brief Counts a GUID and adds it to the list if there is room. The list must be nonpaged.
 */
VOID
NTAPI
WmipAddGuidToList(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount,
    _In_ LPCGUID Guid)
{
    List->TotalCount++;
    if (List->ReturnedCount < MaximumCount)
        List->Entries[List->ReturnedCount++].Guid = *Guid;
}

/**
 * @brief Tells if no provider before this one has the same data block.
 */
_Requires_lock_held_(ProviderListLock)
static
BOOLEAN
WmipIsFirstProvider(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid)
{
    PWMIP_PROVIDER Other;
    PLIST_ENTRY Entry;

    for (Entry = ProviderList.Flink; Entry != &Provider->ListEntry; Entry = Entry->Flink)
    {
        Other = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if (!Other->IsDetached && WmipFindDataBlock(Other, Guid, 0))
            return FALSE;
    }

    return TRUE;
}

/**
 * @brief Lists the data blocks and events of all drivers, each GUID once.
 */
VOID
NTAPI
WmipListProvidedGuids(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount)
{
    PWMIP_DATA_BLOCK DataBlock;
    PWMIP_PROVIDER Provider;
    PLIST_ENTRY Entry;
    KIRQL OldIrql;
    ULONG i;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    for (Entry = ProviderList.Flink; Entry != &ProviderList; Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if (Provider->IsDetached)
            continue;

        for (i = 0; i < Provider->DataBlockCount; i++)
        {
            DataBlock = &Provider->DataBlocks[i];
            if ((WmipFindDataBlock(Provider, &DataBlock->Guid, 0) == DataBlock) &&
                WmipIsFirstProvider(Provider, &DataBlock->Guid))
            {
                WmipAddGuidToList(List, MaximumCount, &DataBlock->Guid);
            }
        }
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);
}

/**
 * @brief Moves on to the next provider of a data block and lets go of the current one.
 */
static
PWMIP_PROVIDER
WmipNextProvider(
    _In_ LPCGUID Guid,
    _In_ ULONG IgnoredFlags,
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
        if (WmipFindDataBlock(Provider, Guid, IgnoredFlags) &&
            ExAcquireRundownProtection(&Provider->Rundown))
        {
            break;
        }

        Provider = NULL;
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (Current)
        ExReleaseRundownProtection(&Current->Rundown);

    return Provider;
}

/**
 * @brief Puts the static names of all instances behind a node, the caller checked the size.
 */
static
VOID
WmipInsertInstanceNames(
    _In_ PWMIP_DATA_BLOCK DataBlock,
    _Inout_ PWNODE_ALL_DATA Wnode,
    _In_ ULONG NodeSize)
{
    ULONG OffsetsOffset = ALIGN_UP_BY(NodeSize, sizeof(ULONG));
    PULONG NameOffsets = (PULONG)((PUCHAR)Wnode + OffsetsOffset);
    ULONG NameOffset = OffsetsOffset + DataBlock->InstanceCount * sizeof(*NameOffsets);
    ULONG i;

    if (Wnode->InstanceCount > DataBlock->InstanceCount)
        return;

    RtlCopyMemory((PUCHAR)Wnode + NameOffset, DataBlock->Names, DataBlock->NamesSize);
    Wnode->WnodeHeader.BufferSize = NameOffset + DataBlock->NamesSize;
    Wnode->OffsetInstanceNameOffsets = OffsetsOffset;
    if (DataBlock->Flags & WMIREG_FLAG_INSTANCE_PDO)
        Wnode->WnodeHeader.Flags |= WNODE_FLAG_PDO_INSTANCE_NAMES;

    for (i = 0; i < DataBlock->InstanceCount; i++)
    {
        NameOffsets[i] = NameOffset;
        NameOffset += sizeof(USHORT) + *(PUSHORT)((PUCHAR)Wnode + NameOffset);
    }
}

/**
 * @brief Adds the static instance names to the answer of a driver.
 *
 * @return The number of bytes the node takes with its names, even if they didn't fit.
 */
static
ULONG
WmipAddInstanceNames(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid,
    _Inout_updates_bytes_(BufferSize) PWNODE_ALL_DATA Wnode,
    _In_ ULONG BufferSize,
    _In_ ULONG NodeSize)
{
    PWMIP_DATA_BLOCK DataBlock;
    ULONG SizeNeeded;

    ExAcquireFastMutex(&Provider->DataBlocksLock);

    SizeNeeded = NodeSize;
    DataBlock = WmipFindDataBlock(Provider, Guid, 0);
    if (!DataBlock || !DataBlock->Names)
        goto Exit;

    SizeNeeded = ALIGN_UP_BY(NodeSize, sizeof(ULONG)) +
                 DataBlock->InstanceCount * sizeof(ULONG) +
                 DataBlock->NamesSize;
    if (SizeNeeded < NodeSize)
    {
        SizeNeeded = 0;
        goto Exit;
    }

    if (SizeNeeded > BufferSize)
        Wnode->WnodeHeader.Flags |= WNODE_FLAG_TOO_SMALL;

    if (!(Wnode->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL))
        WmipInsertInstanceNames(DataBlock, Wnode, NodeSize);

Exit:
    ExReleaseFastMutex(&Provider->DataBlocksLock);
    return SizeNeeded;
}

/**
 * @brief Tells if a provider named the instances of a data block when it registered.
 */
static
BOOLEAN
WmipHasStaticNames(
    _In_ PWMIP_PROVIDER Provider,
    _In_ LPCGUID Guid)
{
    PWMIP_DATA_BLOCK DataBlock;
    BOOLEAN HasNames;

    ExAcquireFastMutex(&Provider->DataBlocksLock);
    DataBlock = WmipFindDataBlock(Provider, Guid, WMIP_FLAGS_WITHOUT_DATA);
    HasNames = DataBlock && DataBlock->Names;
    ExReleaseFastMutex(&Provider->DataBlocksLock);

    return HasNames;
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
    if (WmipHasStaticNames(Provider, Guid))
        Wnode->WnodeHeader.Flags |= WNODE_FLAG_STATIC_INSTANCE_NAMES;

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
        if (SizeNeeded <= BufferSize)
            return 0;

        return WmipAddInstanceNames(Provider, Guid, Wnode, BufferSize, SizeNeeded);
    }

    /* User mode gets to see all of this, so don't trust the size */
    SizeNeeded = Wnode->WnodeHeader.BufferSize;
    if (!Wnode->InstanceCount ||
        (SizeNeeded < FIELD_OFFSET(WNODE_ALL_DATA, OffsetInstanceDataAndLength)) ||
        (SizeNeeded > BufferSize))
    {
        return 0;
    }

    return WmipAddInstanceNames(Provider, Guid, Wnode, BufferSize, SizeNeeded);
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

    while ((Provider = WmipNextProvider(Guid, WMIP_FLAGS_WITHOUT_DATA, Provider)))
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

/**
 * @brief Finds the provider that uses a static name, upper and lower case are the same.
 *
 * @return The provider, the caller releases its rundown protection. NULL if there is none.
 */
static
PWMIP_PROVIDER
WmipFindNamedInstance(
    _In_ LPCGUID Guid,
    _In_ PCUNICODE_STRING Name,
    _Out_ PULONG InstanceIndex)
{
    PWMIP_PROVIDER Provider = NULL;
    PWMIP_DATA_BLOCK DataBlock;
    UNICODE_STRING Candidate;
    BOOLEAN IsFound = FALSE;
    PUSHORT Counted;
    ULONG i;

    while (!IsFound && (Provider = WmipNextProvider(Guid, WMIP_FLAGS_WITHOUT_DATA, Provider)))
    {
        ExAcquireFastMutex(&Provider->DataBlocksLock);

        DataBlock = WmipFindDataBlock(Provider, Guid, WMIP_FLAGS_WITHOUT_DATA);
        Counted = DataBlock ? DataBlock->Names : NULL;
        for (i = 0; Counted && !IsFound && (i < DataBlock->InstanceCount); i++)
        {
            Candidate.Buffer = (PWCH)(Counted + 1);
            Candidate.MaximumLength = *Counted;
            Candidate.Length = *Counted - sizeof(UNICODE_NULL);
            IsFound = RtlEqualUnicodeString(&Candidate, Name, TRUE);
            *InstanceIndex = i;
            Counted += 1 + *Counted / sizeof(WCHAR);
        }

        ExReleaseFastMutex(&Provider->DataBlocksLock);
    }

    return Provider;
}

/**
 * @brief Sends a request for a single instance, item or method to the driver that has it.
 *
 * All of them begin like a WNODE_SINGLE_INSTANCE, up to the instance index.
 */
NTSTATUS
NTAPI
WmipSendInstanceRequest(
    _In_ LPCGUID Guid,
    _In_ UCHAR MinorFunction,
    _Inout_updates_bytes_(BufferSize) PVOID Request,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnSize)
{
    PWNODE_SINGLE_INSTANCE Wnode = Request;
    UNICODE_STRING Name = { 0 };
    PWMIP_PROVIDER Provider;
    ULONG_PTR Information;
    NTSTATUS Status, NotFoundStatus;
    PUSHORT Counted;

    *ReturnSize = 0;

    if (!WmipIsDataBlockProvided(Guid, WMIP_FLAGS_WITHOUT_DATA))
        return STATUS_WMI_GUID_DISCONNECTED;

    if (Wnode->OffsetInstanceName)
    {
        Counted = (PUSHORT)((PUCHAR)Wnode + Wnode->OffsetInstanceName);
        Name.Buffer = (PWCH)(Counted + 1);
        Name.MaximumLength = *Counted;
        Name.Length = (USHORT)(wcsnlen(Name.Buffer, *Counted / sizeof(WCHAR)) * sizeof(WCHAR));
    }

    Wnode->WnodeHeader.Guid = *Guid;

    Provider = WmipFindNamedInstance(Guid, &Name, &Wnode->InstanceIndex);
    if (Provider)
    {
        Wnode->WnodeHeader.Flags |= WNODE_FLAG_STATIC_INSTANCE_NAMES;
        Wnode->WnodeHeader.ProviderId = Provider->ProviderId;
        Status = WmipCallProvider(Provider,
                                  MinorFunction,
                                  &Wnode->WnodeHeader.Guid,
                                  Wnode,
                                  BufferSize,
                                  &Information);
        ExReleaseRundownProtection(&Provider->Rundown);
        goto Exit;
    }

    NotFoundStatus = STATUS_WMI_INSTANCE_NOT_FOUND;
    if ((MinorFunction == IRP_MN_CHANGE_SINGLE_ITEM) || (MinorFunction == IRP_MN_EXECUTE_METHOD))
        NotFoundStatus = STATUS_WMI_ITEMID_NOT_FOUND;

    /* Only the drivers themselves know their dynamic names, so try one after the other */
    Status = NotFoundStatus;
    while ((Provider = WmipNextProvider(Guid, WMIP_FLAGS_WITHOUT_DATA, Provider)))
    {
        if (WmipHasStaticNames(Provider, Guid))
            continue;

        Wnode->WnodeHeader.ProviderId = Provider->ProviderId;
        Status = WmipCallProvider(Provider,
                                  MinorFunction,
                                  &Wnode->WnodeHeader.Guid,
                                  Wnode,
                                  BufferSize,
                                  &Information);
        if ((Status != STATUS_WMI_INSTANCE_NOT_FOUND) && (Status != STATUS_WMI_GUID_NOT_FOUND))
        {
            ExReleaseRundownProtection(&Provider->Rundown);
            break;
        }

        Status = NotFoundStatus;
    }

Exit:
    if (!NT_SUCCESS(Status))
        return Status;

    if (Information > BufferSize)
        return STATUS_INVALID_PARAMETER;

    *ReturnSize = (ULONG)Information;
    return Status;
}

/**
 * @brief Has all providers of a data block turn their events or their collection on or off.
 *
 * The caller holds the event control lock.
 */
VOID
NTAPI
WmipControlProviders(
    _In_ LPCGUID Guid,
    _In_ BOOLEAN IsCollection,
    _In_ BOOLEAN Enable)
{
    PWMIP_PROVIDER Provider = NULL;

    while ((Provider = WmipNextProvider(Guid, WMIP_FLAGS_WITHOUT_EVENTS, Provider)))
        WmipControlProvider(Provider, Guid, IsCollection, Enable);
}

BOOLEAN
NTAPI
WmipIsKernelTraceProvider(
    _In_ LPCGUID Guid)
{
    PWMIP_DATA_BLOCK DataBlock;
    PWMIP_PROVIDER Provider;
    BOOLEAN IsFound = FALSE;
    PLIST_ENTRY Entry;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    for (Entry = ProviderList.Flink; !IsFound && (Entry != &ProviderList); Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        DataBlock = Provider->IsDetached ? NULL : WmipFindDataBlock(Provider, Guid, 0);
        IsFound = DataBlock && (DataBlock->Flags & WMIREG_FLAG_TRACE_CONTROL_GUID);
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return IsFound;
}

/**
 * @brief Has all drivers with this trace provider start or stop to write events.
 *
 * The caller holds the event control lock.
 */
VOID
NTAPI
WmipControlTraceProviders(
    _In_ LPCGUID Guid,
    _In_ TRACEHANDLE TraceHandle,
    _In_ BOOLEAN Enable)
{
    PWMIP_PROVIDER Provider = NULL;

    while ((Provider = WmipNextProvider(Guid, 0, Provider)))
        WmipControlTraceProvider(Provider, Guid, TraceHandle, Enable);
}

/**
 * @brief Finds a provider by its ID, the caller releases its rundown protection.
 */
static
PWMIP_PROVIDER
WmipFindProviderById(
    _In_ ULONG ProviderId)
{
    PWMIP_PROVIDER Provider = NULL;
    PLIST_ENTRY Entry;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    for (Entry = ProviderList.Flink; Entry != &ProviderList; Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if ((Provider->ProviderId == ProviderId) &&
            ExAcquireRundownProtection(&Provider->Rundown))
        {
            break;
        }

        Provider = NULL;
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return Provider;
}

/**
 * @brief Queries the data for an event that only tells where its data is.
 *
 * @return The complete event from the pool, NULL if the driver doesn't have the data.
 */
PWNODE_HEADER
NTAPI
WmipQueryReferencedEvent(
    _In_ PWNODE_EVENT_REFERENCE Reference)
{
    ULONG Flags = Reference->WnodeHeader.Flags & WNODE_FLAG_STATIC_INSTANCE_NAMES;
    ULONG DataOffset = FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData);
    ULONG Size, SizeNeeded, NameSize = 0, i;
    PWNODE_SINGLE_INSTANCE Event = NULL;
    PWMIP_PROVIDER Provider;
    ULONG_PTR Information;
    NTSTATUS Status;

    Provider = WmipFindProviderById(Reference->WnodeHeader.ProviderId);
    if (!Provider)
        return NULL;

    /* The name is a counted string */
    if (!Flags)
        NameSize = sizeof(USHORT) + *(PUSHORT)Reference->TargetInstanceName;

    DataOffset = ALIGN_UP_BY(DataOffset + NameSize, sizeof(ULONG64));
    if (Reference->TargetDataBlockSize > MAXLONG - DataOffset)
        goto Exit;

    /* If the driver was wrong about the size, there is a second try */
    Size = DataOffset + Reference->TargetDataBlockSize;
    for (i = 0; i < 2; i++)
    {
        Event = ExAllocatePoolWithTag(NonPagedPool, Size, TAG_WMI_PROVIDER);
        if (!Event)
            break;

        RtlZeroMemory(Event, Size);
        Event->WnodeHeader.BufferSize = Size;
        Event->WnodeHeader.ProviderId = Reference->WnodeHeader.ProviderId;
        Event->WnodeHeader.Version = Reference->WnodeHeader.Version;
        Event->WnodeHeader.Guid = Reference->TargetGuid;
        Event->WnodeHeader.Flags = WNODE_FLAG_SINGLE_INSTANCE | Flags;
        Event->DataBlockOffset = DataOffset;
        if (NameSize)
        {
            Event->OffsetInstanceName = FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData);
            RtlCopyMemory(Event->VariableData, Reference->TargetInstanceName, NameSize);
        }
        else
        {
            Event->InstanceIndex = Reference->TargetInstanceIndex;
        }

        Status = WmipCallProvider(Provider,
                                  IRP_MN_QUERY_SINGLE_INSTANCE,
                                  &Event->WnodeHeader.Guid,
                                  Event,
                                  Size,
                                  &Information);
        if (NT_SUCCESS(Status) &&
            !(Event->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL) &&
            (Event->WnodeHeader.BufferSize <= Size))
        {
            Event->WnodeHeader.Linkage = 0;
            Event->WnodeHeader.Flags |= WNODE_FLAG_EVENT_ITEM |
                (Reference->WnodeHeader.Flags & WNODE_FLAG_SEVERITY_MASK);
            break;
        }

        SizeNeeded = 0;
        if (NT_SUCCESS(Status) && (Event->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL))
            SizeNeeded = ((PWNODE_TOO_SMALL)Event)->SizeNeeded;

        ExFreePoolWithTag(Event, TAG_WMI_PROVIDER);
        Event = NULL;

        if (SizeNeeded <= Size)
            break;

        Size = SizeNeeded;
    }

Exit:
    ExReleaseRundownProtection(&Provider->Rundown);
    return (PWNODE_HEADER)Event;
}

/**
 * @brief Adds the static names to an event, the driver only knows the instance indexes.
 *
 * @return A copy from the pool, or the event itself if there is nothing to add.
 */
PWNODE_HEADER
NTAPI
WmipAddEventNames(
    _Inout_ PWNODE_HEADER Event)
{
    static const ULONG NodeFlags =
        WNODE_FLAG_ALL_DATA | WNODE_FLAG_SINGLE_INSTANCE | WNODE_FLAG_SINGLE_ITEM;
    PWNODE_ALL_DATA AllData = (PWNODE_ALL_DATA)Event;
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Event;
    PWNODE_HEADER NamedEvent = NULL;
    ULONG Size, NamesSize, NameOffset, i;
    PWMIP_DATA_BLOCK DataBlock;
    PWMIP_PROVIDER Provider;
    PUSHORT Counted;

    if (!(Event->Flags & WNODE_FLAG_STATIC_INSTANCE_NAMES) ||
        !(Event->Flags & NodeFlags) ||
        (Event->BufferSize < sizeof(*AllData)))
    {
        return Event;
    }

    /* The offset stays 0 if the names can't be found */
    if (Event->Flags & WNODE_FLAG_ALL_DATA)
        AllData->OffsetInstanceNameOffsets = 0;
    else
        Instance->OffsetInstanceName = 0;

    Provider = WmipFindProviderById(Event->ProviderId);
    if (!Provider)
        return Event;

    /* Only this worker and the refresh worker need the names, so holding the lock is fine */
    ExAcquireFastMutex(&Provider->DataBlocksLock);
    DataBlock = WmipFindDataBlock(Provider, &Event->Guid, 0);
    if (!DataBlock || !DataBlock->Names)
        goto Exit;

    /* Offsets for all instances, or only one of the names */
    NamesSize = DataBlock->NamesSize + (DataBlock->InstanceCount + 1) * sizeof(ULONG);
    if (Event->BufferSize > MAXLONG - NamesSize)
        goto Exit;

    Size = Event->BufferSize + NamesSize;
    NamedEvent = ExAllocatePoolWithTag(PagedPool, Size, TAG_WMI_PROVIDER);
    if (!NamedEvent)
        goto Exit;

    RtlZeroMemory(NamedEvent, Size);
    RtlCopyMemory(NamedEvent, Event, Event->BufferSize);

    if (Event->Flags & WNODE_FLAG_ALL_DATA)
    {
        WmipInsertInstanceNames(DataBlock, (PWNODE_ALL_DATA)NamedEvent, Event->BufferSize);
        goto Exit;
    }

    if (Instance->InstanceIndex >= DataBlock->InstanceCount)
        goto Exit;

    Counted = DataBlock->Names;
    for (i = 0; i < Instance->InstanceIndex; i++)
        Counted += 1 + *Counted / sizeof(WCHAR);

    NameOffset = ALIGN_UP_BY(Event->BufferSize, sizeof(WCHAR));
    RtlCopyMemory((PUCHAR)NamedEvent + NameOffset, Counted, sizeof(USHORT) + *Counted);
    ((PWNODE_SINGLE_INSTANCE)NamedEvent)->OffsetInstanceName = NameOffset;
    NamedEvent->BufferSize = NameOffset + sizeof(USHORT) + *Counted;
    if (DataBlock->Flags & WMIREG_FLAG_INSTANCE_PDO)
        NamedEvent->Flags |= WNODE_FLAG_PDO_INSTANCE_NAMES;

Exit:
    ExReleaseFastMutex(&Provider->DataBlocksLock);
    ExReleaseRundownProtection(&Provider->Rundown);
    return NamedEvent ? NamedEvent : Event;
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

/**
 * @brief Finds the instances that a driver named after a device.
 *
 * DevicePath belongs to the device, so the caller needs a reference to it.
 */
NTSTATUS
NTAPI
WmipFindDeviceInstance(
    _In_ LPCGUID Guid,
    _In_ PDEVICE_OBJECT PhysicalDeviceObject,
    _Outptr_ PUNICODE_STRING *DevicePath,
    _Out_ PULONG BaseIndex)
{
    PDEVICE_NODE DeviceNode = IopGetDeviceNode(PhysicalDeviceObject);
    PWMIP_PROVIDER Provider = NULL;
    PWMIP_DATA_BLOCK DataBlock;
    BOOLEAN IsFound = FALSE;
    UNICODE_STRING BaseName;

    *DevicePath = NULL;
    *BaseIndex = 0;

    if (!DeviceNode || !DeviceNode->InstancePath.Length)
        return STATUS_INVALID_DEVICE_REQUEST;

    while (!IsFound && (Provider = WmipNextProvider(Guid, 0, Provider)))
    {
        ExAcquireFastMutex(&Provider->DataBlocksLock);

        /* The base name ends with an underscore */
        DataBlock = WmipFindDataBlock(Provider, Guid, 0);
        if (DataBlock && DataBlock->Names &&
            (DataBlock->BaseNameLength == DeviceNode->InstancePath.Length + sizeof(WCHAR)))
        {
            BaseName.Buffer = (PWCH)((PUSHORT)DataBlock->Names + 1);
            BaseName.Length = BaseName.MaximumLength = DeviceNode->InstancePath.Length;
            IsFound = RtlEqualUnicodeString(&BaseName, &DeviceNode->InstancePath, TRUE) &&
                      (BaseName.Buffer[BaseName.Length / sizeof(WCHAR)] == L'_');
            *BaseIndex = DataBlock->BaseIndex;
        }

        ExReleaseFastMutex(&Provider->DataBlocksLock);
    }

    if (!IsFound)
        return STATUS_WMI_INSTANCE_NOT_FOUND;

    ExReleaseRundownProtection(&Provider->Rundown);
    *DevicePath = &DeviceNode->InstancePath;
    return STATUS_SUCCESS;
}

/**
 * @brief Finds the physical device behind an open file, the caller dereferences it.
 */
NTSTATUS
NTAPI
WmipGetFileDevice(
    _In_ HANDLE FileHandle,
    _In_ KPROCESSOR_MODE AccessMode,
    _Outptr_ PDEVICE_OBJECT *PhysicalDeviceObject)
{
    PDEVICE_NODE DeviceNode;
    PFILE_OBJECT FileObject;
    NTSTATUS Status;

    Status = ObReferenceObjectByHandle(FileHandle,
                                       0,
                                       IoFileObjectType,
                                       AccessMode,
                                       (PVOID*)&FileObject,
                                       NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    /* The driver already referenced the device for us */
    Status = IopGetRelatedTargetDevice(FileObject, &DeviceNode);
    if (NT_SUCCESS(Status))
        *PhysicalDeviceObject = DeviceNode->PhysicalDeviceObject;

    ObDereferenceObject(FileObject);
    return Status;
}

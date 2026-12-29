/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Keeps track of the MOF resources that describe WMI data blocks
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#include "wmip.h"

#define NDEBUG
#include <debug.h>

#define TAG_WMI_MOF 'MimW'

/* One for each provider that named a resource, so several can have the same names */
typedef struct _WMIP_MOF_SOURCE
{
    LIST_ENTRY ListEntry;
    PWMIP_PROVIDER Provider;
    PWSTR ResourceName;
    WCHAR RegistryPath[ANYSIZE_ARRAY];
} WMIP_MOF_SOURCE, *PWMIP_MOF_SOURCE;

static FAST_MUTEX MofSourceLock;
static LIST_ENTRY MofSourceList;

VOID
NTAPI
WmipInitializeMofSources(VOID)
{
    ExInitializeFastMutex(&MofSourceLock);
    InitializeListHead(&MofSourceList);
}

/**
 * @brief Finds the first entry with these names. The caller holds MofSourceLock.
 */
static
PWMIP_MOF_SOURCE
WmipFindMofSource(
    _In_ PCWSTR RegistryPath,
    _In_ PCWSTR ResourceName)
{
    PWMIP_MOF_SOURCE Source;
    PLIST_ENTRY Entry;

    for (Entry = MofSourceList.Flink; Entry != &MofSourceList; Entry = Entry->Flink)
    {
        Source = CONTAINING_RECORD(Entry, WMIP_MOF_SOURCE, ListEntry);
        if (!wcscmp(Source->RegistryPath, RegistryPath) &&
            !wcscmp(Source->ResourceName, ResourceName))
        {
            return Source;
        }
    }

    return NULL;
}

/**
 * @brief Raises an event for a MOF resource, the data are the two names with their lengths.
 */
static
VOID
WmipReportMofSource(
    _In_ PWMIP_MOF_SOURCE Source,
    _In_ BOOLEAN IsAdded)
{
    static const GUID AddedGuid =
        { 0xb48d49a2, 0xe777, 0x11d0, { 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
    static const GUID RemovedGuid =
        { 0xb48d49a3, 0xe777, 0x11d0, { 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
    ULONG PathSize = (ULONG)(wcslen(Source->RegistryPath) + 1) * sizeof(WCHAR);
    ULONG NameSize = (ULONG)(wcslen(Source->ResourceName) + 1) * sizeof(WCHAR);
    PWNODE_SINGLE_INSTANCE Wnode;
    ULONG DataOffset, Size;
    PUSHORT Counted;

    /* The instance has an empty name, and the data is aligned */
    DataOffset = ALIGN_UP_BY(sizeof(*Wnode) + sizeof(USHORT), sizeof(ULONG64));
    Size = DataOffset + 2 * sizeof(USHORT) + PathSize + NameSize;

    /* The event worker frees it */
    Wnode = ExAllocatePoolWithTag(NonPagedPool, Size, TAG_WMI_MOF);
    if (!Wnode)
        return;

    RtlZeroMemory(Wnode, DataOffset);
    Wnode->WnodeHeader.BufferSize = Size;
    Wnode->WnodeHeader.ProviderId = 1;
    Wnode->WnodeHeader.Version = 1;
    Wnode->WnodeHeader.Guid = IsAdded ? AddedGuid : RemovedGuid;
    Wnode->WnodeHeader.Flags = WNODE_FLAG_SINGLE_INSTANCE |
                               WNODE_FLAG_EVENT_ITEM |
                               WNODE_FLAG_INTERNAL;
    KeQuerySystemTime(&Wnode->WnodeHeader.TimeStamp);
    Wnode->OffsetInstanceName = sizeof(*Wnode);
    Wnode->DataBlockOffset = DataOffset;
    Wnode->SizeDataBlock = Size - DataOffset;

    Counted = (PUSHORT)((PUCHAR)Wnode + DataOffset);
    *Counted++ = (USHORT)PathSize;
    RtlCopyMemory(Counted, Source->RegistryPath, PathSize);

    Counted = (PUSHORT)((PUCHAR)Counted + PathSize);
    *Counted++ = (USHORT)NameSize;
    RtlCopyMemory(Counted, Source->ResourceName, NameSize);

    if (!NT_SUCCESS(WmipAddPendingEvent(&Wnode->WnodeHeader)))
        ExFreePoolWithTag(Wnode, TAG_WMI_MOF);
}

/**
 * @brief Remembers the MOF resource that a driver named together with its data blocks.
 */
VOID
NTAPI
WmipAddMofSource(
    _In_ PWMIP_PROVIDER Provider,
    _In_ PCUNICODE_STRING RegistryPath,
    _In_ PCUNICODE_STRING ResourceName)
{
    PWMIP_MOF_SOURCE NewSource, Source;
    BOOLEAN IsNew, IsKnown = FALSE;
    PLIST_ENTRY Entry;

    if (!RegistryPath->Length || !ResourceName->Length)
        return;

    NewSource = ExAllocatePoolWithTag(PagedPool,
                                      FIELD_OFFSET(WMIP_MOF_SOURCE, RegistryPath) +
                                      RegistryPath->Length + ResourceName->Length +
                                      2 * sizeof(UNICODE_NULL),
                                      TAG_WMI_MOF);
    if (!NewSource)
        return;

    NewSource->Provider = Provider;
    RtlCopyMemory(NewSource->RegistryPath, RegistryPath->Buffer, RegistryPath->Length);
    NewSource->RegistryPath[RegistryPath->Length / sizeof(WCHAR)] = UNICODE_NULL;
    NewSource->ResourceName = &NewSource->RegistryPath[RegistryPath->Length / sizeof(WCHAR) + 1];
    RtlCopyMemory(NewSource->ResourceName, ResourceName->Buffer, ResourceName->Length);
    NewSource->ResourceName[ResourceName->Length / sizeof(WCHAR)] = UNICODE_NULL;

    ExAcquireFastMutex(&MofSourceLock);

    IsNew = !WmipFindMofSource(NewSource->RegistryPath, NewSource->ResourceName);
    for (Entry = MofSourceList.Flink; !IsNew && (Entry != &MofSourceList); Entry = Entry->Flink)
    {
        Source = CONTAINING_RECORD(Entry, WMIP_MOF_SOURCE, ListEntry);
        if ((Source->Provider == Provider) &&
            !wcscmp(Source->RegistryPath, NewSource->RegistryPath) &&
            !wcscmp(Source->ResourceName, NewSource->ResourceName))
        {
            IsKnown = TRUE;
            break;
        }
    }

    if (!IsKnown)
        InsertTailList(&MofSourceList, &NewSource->ListEntry);
    if (IsNew)
        WmipReportMofSource(NewSource, TRUE);

    ExReleaseFastMutex(&MofSourceLock);

    if (IsKnown)
        ExFreePoolWithTag(NewSource, TAG_WMI_MOF);
}

/**
 * @brief Forgets the MOF resources of a provider that goes away.
 */
VOID
NTAPI
WmipRemoveMofSources(
    _In_ PWMIP_PROVIDER Provider)
{
    PWMIP_MOF_SOURCE Source;
    PLIST_ENTRY Entry;

    ExAcquireFastMutex(&MofSourceLock);

    Entry = MofSourceList.Flink;
    while (Entry != &MofSourceList)
    {
        Source = CONTAINING_RECORD(Entry, WMIP_MOF_SOURCE, ListEntry);
        Entry = Entry->Flink;
        if (Source->Provider != Provider)
            continue;

        RemoveEntryList(&Source->ListEntry);
        if (!WmipFindMofSource(Source->RegistryPath, Source->ResourceName))
            WmipReportMofSource(Source, FALSE);
        ExFreePoolWithTag(Source, TAG_WMI_MOF);
    }

    ExReleaseFastMutex(&MofSourceLock);
}

/**
 * @brief Handles IOCTL_WMI_LIST_MOF_RESOURCES. A short buffer only gets the size it needs.
 */
NTSTATUS
NTAPI
WmipListMofSources(
    _Out_writes_bytes_(*OutputLength) PWMI_MOF_SOURCES List,
    _Inout_ PULONG OutputLength)
{
    ULONG Count = 0, Size, Offset, PathSize, NameSize;
    PWMIP_MOF_SOURCE Source;
    PLIST_ENTRY Entry;

    if (*OutputLength < sizeof(*List))
        return STATUS_BUFFER_TOO_SMALL;

    ExAcquireFastMutex(&MofSourceLock);

    Size = FIELD_OFFSET(WMI_MOF_SOURCES, Entries);
    for (Entry = MofSourceList.Flink; Entry != &MofSourceList; Entry = Entry->Flink)
    {
        Source = CONTAINING_RECORD(Entry, WMIP_MOF_SOURCE, ListEntry);
        if (WmipFindMofSource(Source->RegistryPath, Source->ResourceName) != Source)
            continue;

        Count++;
        Size += sizeof(List->Entries[0]) +
                (ULONG)(wcslen(Source->RegistryPath) + 1) * sizeof(WCHAR) +
                (ULONG)(wcslen(Source->ResourceName) + 1) * sizeof(WCHAR);
    }

    if (Size > *OutputLength)
    {
        List->SizeNeeded = Size;
        *OutputLength = sizeof(List->SizeNeeded);
        ExReleaseFastMutex(&MofSourceLock);
        return STATUS_SUCCESS;
    }

    RtlZeroMemory(List, sizeof(*List));
    Offset = FIELD_OFFSET(WMI_MOF_SOURCES, Entries[Count]);
    for (Entry = MofSourceList.Flink; Entry != &MofSourceList; Entry = Entry->Flink)
    {
        Source = CONTAINING_RECORD(Entry, WMIP_MOF_SOURCE, ListEntry);
        if (WmipFindMofSource(Source->RegistryPath, Source->ResourceName) != Source)
            continue;

        PathSize = (ULONG)(wcslen(Source->RegistryPath) + 1) * sizeof(WCHAR);
        NameSize = (ULONG)(wcslen(Source->ResourceName) + 1) * sizeof(WCHAR);

        List->Entries[List->Count].PathOffset = Offset;
        List->Entries[List->Count].NameOffset = Offset + PathSize;
        List->Entries[List->Count].Flags = 0;
        List->Count++;

        RtlCopyMemory((PUCHAR)List + Offset, Source->RegistryPath, PathSize);
        RtlCopyMemory((PUCHAR)List + Offset + PathSize, Source->ResourceName, NameSize);
        Offset += PathSize + NameSize;
    }

    /* An empty list still has room for one entry */
    *OutputLength = max(Offset, sizeof(*List));

    ExReleaseFastMutex(&MofSourceLock);
    return STATUS_SUCCESS;
}

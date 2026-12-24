/*
 * PROJECT:         ReactOS Kernel
 * LICENSE:         GPL - See COPYING in the top level directory
 * FILE:            ntoskrnl/wmi/smbios.c
 * PURPOSE:         I/O Windows Management Instrumentation (WMI) Support
 * PROGRAMMERS:     Alex Ionescu (alex.ionescu@reactos.org)
 */

/* INCLUDES *****************************************************************/

#include <ntoskrnl.h>
#include <wmiguid.h>
#include <wmidata.h>
#include <wmistr.h>

#include "wmip.h"

#define NDEBUG
#include <debug.h>


/* FUNCTIONS *****************************************************************/

typedef struct _SMBIOS21_ENTRY_POINT
{
 	CHAR AnchorString[4];
 	UCHAR Checksum;
 	UCHAR Length;
 	UCHAR MajorVersion;
 	UCHAR MinorVersion;
 	USHORT MaxStructureSize;
 	UCHAR EntryPointRevision;
 	CHAR FormattedArea[5];
 	CHAR AnchorString2[5];
 	UCHAR Checksum2;
 	USHORT TableLength;
 	ULONG TableAddress;
 	USHORT NumberOfStructures;
 	UCHAR BCDRevision;
} SMBIOS21_ENTRY_POINT, *PSMBIOS21_ENTRY_POINT;

typedef struct _SMBIOS30_ENTRY_POINT
{
 	CHAR AnchorString[5];
 	UCHAR Checksum;
 	UCHAR Length;
 	UCHAR MajorVersion;
 	UCHAR MinorVersion;
 	UCHAR Docref;
    UCHAR Revision;
    UCHAR Reserved;
    ULONG TableMaxSize;
    ULONG64 TableAddress;
} SMBIOS30_ENTRY_POINT, *PSMBIOS30_ENTRY_POINT;

static
BOOLEAN
GetEntryPointData(
    _In_ const UCHAR *EntryPointAddress,
    _Out_ PULONG64 TableAddress,
    _Out_ PULONG TableSize,
    _Out_ PMSSmBios_RawSMBiosTables BiosTablesHeader)
{
    PSMBIOS21_ENTRY_POINT EntryPoint21;
    PSMBIOS30_ENTRY_POINT EntryPoint30;
    UCHAR Checksum;
    ULONG i;

    /* Check for SMBIOS 2.1 entry point */
    EntryPoint21 = (PSMBIOS21_ENTRY_POINT)EntryPointAddress;
    if (RtlEqualMemory(EntryPoint21->AnchorString, "_SM_", 4))
    {
        if (EntryPoint21->Length > 32)
            return FALSE;

        /* Calculate the checksum */
        Checksum = 0;
        for (i = 0; i < EntryPoint21->Length; i++)
        {
            Checksum += EntryPointAddress[i];
        }

        if (Checksum != 0)
            return FALSE;

        *TableAddress = EntryPoint21->TableAddress;
        *TableSize = EntryPoint21->TableLength;
        BiosTablesHeader->Used20CallingMethod = 0;
        BiosTablesHeader->SmbiosMajorVersion = EntryPoint21->MajorVersion;
        BiosTablesHeader->SmbiosMinorVersion = EntryPoint21->MinorVersion;
        BiosTablesHeader->DmiRevision = 2;
        BiosTablesHeader->Size = EntryPoint21->TableLength;
        return TRUE;
    }

    /* Check for SMBIOS 3.0 entry point */
    EntryPoint30 = (PSMBIOS30_ENTRY_POINT)EntryPointAddress;
    if (RtlEqualMemory(EntryPoint30->AnchorString, "_SM3_", 5))
    {
        if (EntryPoint30->Length > 32)
            return FALSE;

        /* Calculate the checksum */
        Checksum = 0;
        for (i = 0; i < EntryPoint30->Length; i++)
        {
            Checksum += EntryPointAddress[i];
        }

        if (Checksum != 0)
            return FALSE;

        *TableAddress = EntryPoint30->TableAddress;
        *TableSize = EntryPoint30->TableMaxSize;
        BiosTablesHeader->Used20CallingMethod = 0;
        BiosTablesHeader->SmbiosMajorVersion = EntryPoint30->MajorVersion;
        BiosTablesHeader->SmbiosMinorVersion = EntryPoint30->MinorVersion;
        BiosTablesHeader->DmiRevision = 3;
        BiosTablesHeader->Size = EntryPoint30->TableMaxSize;
        return TRUE;
    }

    return FALSE;
}

_At_(*OutTableData, __drv_allocatesMem(Mem))
NTSTATUS
NTAPI
WmipGetRawSMBiosTableData(
    _Outptr_opt_result_buffer_(*OutDataSize) PVOID *OutTableData,
    _Out_ PULONG OutDataSize)
{
    static const SIZE_T SearchSize = 0x10000;
    static const ULONG HeaderSize = FIELD_OFFSET(MSSmBios_RawSMBiosTables, SMBiosData);
    PHYSICAL_ADDRESS PhysicalAddress;
    PUCHAR EntryPointMapping;
    MSSmBios_RawSMBiosTables BiosTablesHeader;
    PVOID BiosTables, TableMapping;
    ULONG Offset, TableSize;
    ULONG64 TableAddress = 0;

    /* This is where the range for the entry point starts */
    PhysicalAddress.QuadPart = 0xF0000;

    /* Map the range into the system address space */
    EntryPointMapping = MmMapIoSpace(PhysicalAddress, SearchSize, MmCached);
    if (EntryPointMapping == NULL)
    {
        DPRINT1("Failed to map range for SMBIOS entry point\n");
        return STATUS_UNSUCCESSFUL;
    }

    /* Loop the table memory in 16 byte steps */
    for (Offset = 0; Offset <= (0x10000 - 32); Offset += 16)
    {
        /* Check if we have an entry point here and get it's data */
        if (GetEntryPointData(EntryPointMapping + Offset,
                              &TableAddress,
                              &TableSize,
                              &BiosTablesHeader))
        {
            break;
        }
    }

    /* Unmap the entry point */
    MmUnmapIoSpace(EntryPointMapping, SearchSize);

    /* Did we find anything */
    if (TableAddress == 0)
    {
        DPRINT1("Could not find the SMBIOS entry point\n");
        return STATUS_NOT_FOUND;
    }

    /* Check if the caller asked for the buffer */
    if (OutTableData != NULL)
    {
        /* Allocate a buffer for the result */
        BiosTables = ExAllocatePoolWithTag(PagedPool,
                                           HeaderSize + TableSize,
                                           'BTMS');
        if (BiosTables == NULL)
        {
            DPRINT1("Failed to allocate %lu bytes for the SMBIOS table\n",
                    HeaderSize + TableSize);
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        /* Copy the header */
        RtlCopyMemory(BiosTables, &BiosTablesHeader, HeaderSize);

        /* This is where the table is */
        PhysicalAddress.QuadPart = TableAddress;

        /* Map the table into the system address space */
        TableMapping = MmMapIoSpace(PhysicalAddress, TableSize, MmCached);
        if (TableMapping == NULL)
        {
            ExFreePoolWithTag(BiosTables, 'BTMS');
            return STATUS_UNSUCCESSFUL;
        }

        /* Copy the table */
        RtlCopyMemory((PUCHAR)BiosTables + HeaderSize, TableMapping, TableSize);

        /* Unmap the table */
        MmUnmapIoSpace(TableMapping, TableSize);

        *OutTableData = BiosTables;
    }

    *OutDataSize = HeaderSize + TableSize;
    return STATUS_SUCCESS;
}


/**
 * @brief Describes the only data block of the kernel, with its one instance.
 */
static
NTSTATUS
WmipDescribeSMBiosBlock(
    _Out_writes_bytes_(BufferSize) PWMIREGINFOW RegInfo,
    _In_ ULONG BufferSize,
    _Out_ PULONG_PTR Information)
{
    static const WCHAR InstanceName[] = L"SMBiosData";
    const USHORT NameLength = sizeof(InstanceName) - sizeof(UNICODE_NULL);
    const ULONG NameOffset = FIELD_OFFSET(WMIREGINFOW, WmiRegGuid[1]);
    PUSHORT Name;

    if (BufferSize < NameOffset + sizeof(USHORT) + NameLength)
        return STATUS_BUFFER_TOO_SMALL;

    RtlZeroMemory(RegInfo, NameOffset);
    RegInfo->BufferSize = NameOffset + sizeof(USHORT) + NameLength;
    RegInfo->GuidCount = 1;
    RegInfo->WmiRegGuid[0].Guid = MSSmBios_RawSMBiosTables_GUID;
    RegInfo->WmiRegGuid[0].Flags = WMIREG_FLAG_INSTANCE_LIST;
    RegInfo->WmiRegGuid[0].InstanceCount = 1;
    RegInfo->WmiRegGuid[0].InstanceNameList = NameOffset;

    Name = (PUSHORT)((PUCHAR)RegInfo + NameOffset);
    *Name = NameLength;
    RtlCopyMemory(Name + 1, InstanceName, NameLength);

    *Information = RegInfo->BufferSize;
    return STATUS_SUCCESS;
}

/**
 * @brief Fills in the data of the SMBIOS block, for a query of all instances or of its only one.
 */
static
NTSTATUS
WmipReadSMBiosBlock(
    _In_ UCHAR MinorFunction,
    _Inout_updates_bytes_(BufferSize) PWNODE_HEADER Wnode,
    _In_ ULONG BufferSize,
    _Out_ PULONG_PTR Information)
{
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Wnode;
    PWNODE_TOO_SMALL TooSmall = (PWNODE_TOO_SMALL)Wnode;
    PWNODE_ALL_DATA AllData = (PWNODE_ALL_DATA)Wnode;
    ULONG DataOffset = sizeof(*AllData);
    ULONG TableSize, SizeNeeded;
    PVOID TableData;
    NTSTATUS Status;

    if (MinorFunction == IRP_MN_QUERY_SINGLE_INSTANCE)
    {
        if (!(Wnode->Flags & WNODE_FLAG_STATIC_INSTANCE_NAMES) || Instance->InstanceIndex)
            return STATUS_WMI_INSTANCE_NOT_FOUND;

        DataOffset = Instance->DataBlockOffset;
    }

    Status = WmipGetRawSMBiosTableData(&TableData, &TableSize);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WmipGetRawSMBiosTableData failed: 0x%08lx\n", Status);
        return Status;
    }

    SizeNeeded = DataOffset + TableSize;
    if (SizeNeeded > BufferSize)
    {
        TooSmall->WnodeHeader.BufferSize = sizeof(*TooSmall);
        TooSmall->WnodeHeader.Flags = WNODE_FLAG_TOO_SMALL;
        TooSmall->SizeNeeded = SizeNeeded;
        *Information = sizeof(*TooSmall);
    }
    else
    {
        if (MinorFunction == IRP_MN_QUERY_SINGLE_INSTANCE)
        {
            Instance->SizeDataBlock = TableSize;
        }
        else
        {
            Wnode->Flags |= WNODE_FLAG_FIXED_INSTANCE_SIZE;
            AllData->DataBlockOffset = DataOffset;
            AllData->InstanceCount = 1;
            AllData->FixedInstanceSize = TableSize;
        }

        Wnode->BufferSize = SizeNeeded;
        KeQuerySystemTime(&Wnode->TimeStamp);
        RtlCopyMemory((PUCHAR)Wnode + DataOffset, TableData, TableSize);
        *Information = SizeNeeded;
    }

    ExFreePoolWithTag(TableData, 'BTMS');
    return STATUS_SUCCESS;
}

/**
 * @brief Answers the requests for the SMBIOS tables, which can only be read.
 */
NTSTATUS
NTAPI
WmipHandleSMBiosRequest(
    _In_ PIO_STACK_LOCATION IoStack,
    _Out_ PULONG_PTR Information)
{
    PVOID Buffer = IoStack->Parameters.WMI.Buffer;
    ULONG BufferSize = IoStack->Parameters.WMI.BufferSize;
    PAGED_CODE();

    *Information = 0;

    if ((IoStack->MinorFunction == IRP_MN_REGINFO) ||
        (IoStack->MinorFunction == IRP_MN_REGINFO_EX))
    {
        return WmipDescribeSMBiosBlock(Buffer, BufferSize, Information);
    }

    if (IoStack->MinorFunction > IRP_MN_EXECUTE_METHOD)
        return STATUS_INVALID_DEVICE_REQUEST;

    if (!IsEqualGUID(IoStack->Parameters.WMI.DataPath, &MSSmBios_RawSMBiosTables_GUID))
        return STATUS_WMI_GUID_NOT_FOUND;

    switch (IoStack->MinorFunction)
    {
        case IRP_MN_QUERY_ALL_DATA:
        case IRP_MN_QUERY_SINGLE_INSTANCE:
            return WmipReadSMBiosBlock(IoStack->MinorFunction, Buffer, BufferSize, Information);

        case IRP_MN_CHANGE_SINGLE_INSTANCE:
        case IRP_MN_CHANGE_SINGLE_ITEM:
            return STATUS_WMI_READ_ONLY;

        case IRP_MN_EXECUTE_METHOD:
            return STATUS_INVALID_DEVICE_REQUEST;

        /* There are no events and nothing to collect */
        default:
            return STATUS_SUCCESS;
    }
}

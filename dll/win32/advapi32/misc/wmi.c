/*
 * PROJECT:     ReactOS system libraries
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     User mode access to WMI data blocks
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <advapi32.h>
#include <winioctl.h>
#include <ndk/ldrfuncs.h>
#include <wmium.h>
#include <wmiioctl.h>

static HANDLE WmiDevice;

static
ULONG
GetWmiDevice(
    _Out_ PHANDLE Device)
{
    HANDLE NewDevice;

    if (!WmiDevice)
    {
        NewDevice = CreateFileW(L"\\\\.\\WMIDataDevice",
                                GENERIC_READ | GENERIC_WRITE,
                                0,
                                NULL,
                                OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED,
                                NULL);
        if (NewDevice == INVALID_HANDLE_VALUE)
            return GetLastError();

        /* Another thread may have been faster */
        if (InterlockedCompareExchangePointer(&WmiDevice, NewDevice, NULL))
            CloseHandle(NewDevice);
    }

    *Device = WmiDevice;
    return ERROR_SUCCESS;
}

VOID
CloseWmiDevice(VOID)
{
    if (WmiDevice)
    {
        CloseHandle(WmiDevice);
        WmiDevice = NULL;
    }
}

/**
 * @brief Sends a request to the WMI device and waits. The answer replaces the request in Buffer.
 */
static
ULONG
SendWmiRequest(
    _In_ ULONG IoControlCode,
    _Inout_updates_bytes_(OutputSize) PVOID Buffer,
    _In_ ULONG InputSize,
    _In_ ULONG OutputSize,
    _Out_ PULONG ReturnSize)
{
    OVERLAPPED Overlapped = { 0 };
    ULONG Error = ERROR_SUCCESS;
    HANDLE Device;

    *ReturnSize = 0;

    Error = GetWmiDevice(&Device);
    if (Error != ERROR_SUCCESS)
        return Error;

    Overlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!Overlapped.hEvent)
        return GetLastError();

    if (!DeviceIoControl(Device,
                         IoControlCode,
                         Buffer,
                         InputSize,
                         Buffer,
                         OutputSize,
                         ReturnSize,
                         &Overlapped))
    {
        Error = GetLastError();
        if (Error == ERROR_IO_PENDING)
        {
            Error = ERROR_SUCCESS;
            if (!GetOverlappedResult(Device, &Overlapped, ReturnSize, TRUE))
                Error = GetLastError();
        }
    }

    CloseHandle(Overlapped.hEvent);
    return Error;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiOpenBlock(
    _In_ GUID *Guid,
    _In_ ULONG DesiredAccess,
    _Out_ PWMIHANDLE DataBlockHandle)
{
    static const ULONG QuerySetAccess = WMIGUID_QUERY | WMIGUID_SET | WMIGUID_EXECUTE;
    WCHAR NameBuffer[RTL_NUMBER_OF(L"\\WmiGuid\\00000000-0000-0000-0000-000000000000")];
    OBJECT_ATTRIBUTES ObjectAttributes;
    WMI_OPEN_DATA_BLOCK_REQUEST OpenBlock;
    UNICODE_STRING ObjectName;
    ULONG IoControlCode, ReturnSize, Error;

    if (RtlDllShutdownInProgress())
    {
        SetLastError(ERROR_PROCESS_ABORTED);
        return ERROR_PROCESS_ABORTED;
    }

    /* A handle is either for events or for the data, never for both */
    if (!Guid || !DataBlockHandle ||
        ((DesiredAccess & WMIGUID_NOTIFICATION) && (DesiredAccess & QuerySetAccess)))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return ERROR_INVALID_PARAMETER;
    }

    *DataBlockHandle = NULL;

    if (!DesiredAccess)
        DesiredAccess = QuerySetAccess;

    if (DesiredAccess & WMIGUID_NOTIFICATION)
        IoControlCode = IOCTL_WMI_OPEN_DATA_BLOCK_FOR_EVENTS;
    else
        IoControlCode = IOCTL_WMI_OPEN_DATA_BLOCK_FOR_QUERY;

    swprintf(NameBuffer,
             RTL_NUMBER_OF(NameBuffer),
             L"\\WmiGuid\\%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
             Guid->Data1, Guid->Data2, Guid->Data3,
             Guid->Data4[0], Guid->Data4[1], Guid->Data4[2], Guid->Data4[3],
             Guid->Data4[4], Guid->Data4[5], Guid->Data4[6], Guid->Data4[7]);

    RtlInitUnicodeString(&ObjectName, NameBuffer);
    InitializeObjectAttributes(&ObjectAttributes, &ObjectName, 0, NULL, NULL);

    ZeroMemory(&OpenBlock, sizeof(OpenBlock));
    OpenBlock.ObjectAttributes = &ObjectAttributes;
    OpenBlock.DesiredAccess = DesiredAccess;

    Error = SendWmiRequest(IoControlCode,
                           &OpenBlock,
                           sizeof(OpenBlock),
                           sizeof(OpenBlock),
                           &ReturnSize);
    if (Error == ERROR_SUCCESS)
        *DataBlockHandle = OpenBlock.Handle;

    SetLastError(Error);
    return Error;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiCloseBlock(
    _In_ WMIHANDLE DataBlockHandle)
{
    if (RtlDllShutdownInProgress())
    {
        SetLastError(ERROR_PROCESS_ABORTED);
        return ERROR_PROCESS_ABORTED;
    }

    if (!CloseHandle(DataBlockHandle))
        return GetLastError();

    return ERROR_SUCCESS;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiQueryAllDataW(
    _In_ WMIHANDLE DataBlockHandle,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer)
{
    PWNODE_ALL_DATA Wnode;
    ULONG Size, ReturnSize, Error;

    if (RtlDllShutdownInProgress())
    {
        SetLastError(ERROR_PROCESS_ABORTED);
        return ERROR_PROCESS_ABORTED;
    }

    Size = *BufferSize;
    if (Buffer && (Size > MAXLONG))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return ERROR_INVALID_PARAMETER;
    }

    /* The kernel refuses anything smaller, even when only the size is asked for */
    if (!Buffer || (Size < WMIP_MIN_ALL_DATA_SIZE))
    {
        Buffer = NULL;
        Size = WMIP_MIN_ALL_DATA_SIZE;
    }

    /* The caller's buffer stays untouched unless the query works out */
    Wnode = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!Wnode)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    Wnode->WnodeHeader.BufferSize = sizeof(Wnode->WnodeHeader);
    Wnode->WnodeHeader.Flags = WNODE_FLAG_ALL_DATA;
    Wnode->WnodeHeader.KernelHandle = DataBlockHandle;

    Error = SendWmiRequest(IOCTL_WMI_READ_DATA_BLOCK,
                           Wnode,
                           sizeof(Wnode->WnodeHeader),
                           Size,
                           &ReturnSize);
    if (Error == ERROR_SUCCESS)
    {
        if (Wnode->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL)
        {
            ReturnSize = ((PWNODE_TOO_SMALL)Wnode)->SizeNeeded;
            Error = ERROR_INSUFFICIENT_BUFFER;
        }
        else if (!Buffer)
        {
            Error = ERROR_INSUFFICIENT_BUFFER;
        }
        else
        {
            CopyMemory(Buffer, Wnode, ReturnSize);
        }

        *BufferSize = ReturnSize;
    }

    HeapFree(GetProcessHeap(), 0, Wnode);
    SetLastError(Error);
    return Error;
}

/**
 * @brief Converts a name with a leading byte count to ANSI, in place.
 */
static
ULONG
CountedNameToAnsi(
    _Inout_ PUSHORT CountedName)
{
    ULONG Length = *CountedName;
    ULONG AnsiLength;
    NTSTATUS Status;
    PCHAR Ansi;

    if (!Length)
        return ERROR_SUCCESS;

    Ansi = HeapAlloc(GetProcessHeap(), 0, Length);
    if (!Ansi)
        return ERROR_NOT_ENOUGH_MEMORY;

    Status = RtlUnicodeToMultiByteN(Ansi, Length, &AnsiLength, (PWCH)(CountedName + 1), Length);
    if (NT_SUCCESS(Status))
    {
        CopyMemory(CountedName + 1, Ansi, AnsiLength);
        *CountedName = (USHORT)AnsiLength;
    }

    HeapFree(GetProcessHeap(), 0, Ansi);
    return RtlNtStatusToDosError(Status);
}

static
ULONG
InstanceNamesToAnsi(
    _Inout_ PWNODE_ALL_DATA Wnode)
{
    ULONG Error = ERROR_SUCCESS;
    PULONG NameOffsets;
    ULONG i;

    /* Not every driver names its instances */
    if (!Wnode->OffsetInstanceNameOffsets)
        return ERROR_SUCCESS;

    NameOffsets = (PULONG)((PUCHAR)Wnode + Wnode->OffsetInstanceNameOffsets);
    for (i = 0; (i < Wnode->InstanceCount) && (Error == ERROR_SUCCESS); i++)
        Error = CountedNameToAnsi((PUSHORT)((PUCHAR)Wnode + NameOffsets[i]));

    return Error;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiQueryAllDataA(
    _In_ WMIHANDLE DataBlockHandle,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer)
{
    PWNODE_ALL_DATA Wnode = Buffer;
    ULONG Error;

    Error = WmiQueryAllDataW(DataBlockHandle, BufferSize, Buffer);
    if (Error != ERROR_SUCCESS)
        return Error;

    /* Every provider adds its own node with its own names */
    for (;;)
    {
        Wnode->WnodeHeader.Flags |= WNODE_FLAG_ANSI_INSTANCENAMES;

        Error = InstanceNamesToAnsi(Wnode);
        if ((Error != ERROR_SUCCESS) || !Wnode->WnodeHeader.Linkage)
            break;

        Wnode = (PWNODE_ALL_DATA)((PUCHAR)Wnode + Wnode->WnodeHeader.Linkage);
    }

    SetLastError(Error);
    return Error;
}

/**
 * @brief Finishes a call, the WMI functions return their error and also set it.
 */
static
ULONG
ReturnWmiError(
    _In_ ULONG Error)
{
    SetLastError(Error);
    return Error;
}

static
ULONG
NameToUnicode(
    _In_opt_ PCSTR Name,
    _Out_ PUNICODE_STRING UnicodeName)
{
    if (!Name)
        return ERROR_INVALID_PARAMETER;

    if (!RtlCreateUnicodeStringFromAsciiz(UnicodeName, Name))
        return ERROR_NOT_ENOUGH_MEMORY;

    return ERROR_SUCCESS;
}

/**
 * @brief Allocates a request for one instance, with the instance name after the header.
 *
 * The answer replaces the request, so BufferSize gets room for DataSize bytes at DataOffset.
 */
static
ULONG
CreateInstanceRequest(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ ULONG NodeFlag,
    _In_ ULONG HeaderSize,
    _In_ PCWSTR InstanceName,
    _In_ ULONG DataSize,
    _Outptr_ PVOID *Request,
    _Out_ PULONG DataOffset)
{
    SIZE_T NameLength = wcslen(InstanceName) * sizeof(WCHAR);
    PWNODE_SINGLE_INSTANCE Instance;
    PUSHORT Counted;

    if (NameLength > MAXUSHORT)
        return ERROR_INVALID_PARAMETER;

    *DataOffset = ALIGN_UP_BY(HeaderSize + sizeof(USHORT) + (ULONG)NameLength, sizeof(ULONG64));
    if (DataSize > MAXULONG - *DataOffset)
        return ERROR_NOT_ENOUGH_MEMORY;

    /* All the requests begin like this one */
    Instance = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, *DataOffset + DataSize);
    if (!Instance)
        return ERROR_NOT_ENOUGH_MEMORY;

    Instance->WnodeHeader.BufferSize = *DataOffset + DataSize;
    Instance->WnodeHeader.Flags = NodeFlag;
    Instance->WnodeHeader.KernelHandle = DataBlockHandle;
    Instance->OffsetInstanceName = HeaderSize;

    Counted = (PUSHORT)((PUCHAR)Instance + HeaderSize);
    *Counted = (USHORT)NameLength;
    CopyMemory(Counted + 1, InstanceName, NameLength);

    *Request = Instance;
    return ERROR_SUCCESS;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiQuerySingleInstanceW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCWSTR InstanceName,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer)
{
    ULONG Size, DataSize = 0, DataOffset, ReturnSize, Error;
    PWNODE_SINGLE_INSTANCE Instance;
    PVOID Request;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    if (!InstanceName || !BufferSize || (Buffer && (*BufferSize > MAXLONG)))
        return ReturnWmiError(ERROR_INVALID_PARAMETER);

    Size = Buffer ? *BufferSize : 0;
    if (Size > FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData))
        DataSize = Size - FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData);

    Error = CreateInstanceRequest(DataBlockHandle,
                                  WNODE_FLAG_SINGLE_INSTANCE,
                                  FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData),
                                  InstanceName,
                                  DataSize,
                                  &Request,
                                  &DataOffset);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    Instance = Request;
    Instance->WnodeHeader.BufferSize = DataOffset;
    Instance->DataBlockOffset = DataOffset;

    Error = SendWmiRequest(IOCTL_WMI_READ_INSTANCE,
                           Instance,
                           DataOffset,
                           max(Size, DataOffset),
                           &ReturnSize);
    if (Error == ERROR_SUCCESS)
    {
        if (Instance->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL)
        {
            ReturnSize = ((PWNODE_TOO_SMALL)Instance)->SizeNeeded;
            Error = ERROR_INSUFFICIENT_BUFFER;
        }
        else if (Size < ReturnSize)
        {
            Error = ERROR_INSUFFICIENT_BUFFER;
        }
        else
        {
            CopyMemory(Buffer, Instance, ReturnSize);
        }

        *BufferSize = ReturnSize;
    }

    HeapFree(GetProcessHeap(), 0, Instance);
    return ReturnWmiError(Error);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiQuerySingleInstanceA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCSTR InstanceName,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer)
{
    PWNODE_SINGLE_INSTANCE Instance = Buffer;
    UNICODE_STRING Name;
    ULONG Error;

    Error = NameToUnicode(InstanceName, &Name);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    Error = WmiQuerySingleInstanceW(DataBlockHandle, Name.Buffer, BufferSize, Buffer);
    RtlFreeUnicodeString(&Name);
    if (Error != ERROR_SUCCESS)
        return Error;

    Error = CountedNameToAnsi((PUSHORT)((PUCHAR)Instance + Instance->OffsetInstanceName));
    if (Error == ERROR_SUCCESS)
        Instance->WnodeHeader.Flags |= WNODE_FLAG_ANSI_INSTANCENAMES;

    return ReturnWmiError(Error);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiSetSingleInstanceW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCWSTR InstanceName,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer)
{
    ULONG DataOffset, ReturnSize, Error;
    PWNODE_SINGLE_INSTANCE Instance;
    PVOID Request;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    if (!InstanceName || !ValueBuffer)
        return ReturnWmiError(ERROR_INVALID_PARAMETER);

    Error = CreateInstanceRequest(DataBlockHandle,
                                  WNODE_FLAG_SINGLE_INSTANCE,
                                  FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData),
                                  InstanceName,
                                  ValueBufferSize,
                                  &Request,
                                  &DataOffset);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    Instance = Request;
    Instance->WnodeHeader.Version = Version;
    Instance->DataBlockOffset = DataOffset;
    Instance->SizeDataBlock = ValueBufferSize;
    CopyMemory((PUCHAR)Instance + DataOffset, ValueBuffer, ValueBufferSize);

    Error = SendWmiRequest(IOCTL_WMI_WRITE_INSTANCE,
                           Instance,
                           Instance->WnodeHeader.BufferSize,
                           0,
                           &ReturnSize);

    HeapFree(GetProcessHeap(), 0, Instance);
    return ReturnWmiError(Error);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiSetSingleInstanceA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCSTR InstanceName,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer)
{
    UNICODE_STRING Name;
    ULONG Error;

    Error = NameToUnicode(InstanceName, &Name);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    Error = WmiSetSingleInstanceW(DataBlockHandle,
                                  Name.Buffer,
                                  Version,
                                  ValueBufferSize,
                                  ValueBuffer);
    RtlFreeUnicodeString(&Name);
    return ReturnWmiError(Error);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiSetSingleItemW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCWSTR InstanceName,
    _In_ ULONG DataItemId,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer)
{
    ULONG DataOffset, ReturnSize, Error;
    PWNODE_SINGLE_ITEM Item;
    PVOID Request;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    if (!InstanceName || !ValueBuffer)
        return ReturnWmiError(ERROR_INVALID_PARAMETER);

    Error = CreateInstanceRequest(DataBlockHandle,
                                  WNODE_FLAG_SINGLE_ITEM,
                                  FIELD_OFFSET(WNODE_SINGLE_ITEM, VariableData),
                                  InstanceName,
                                  ValueBufferSize,
                                  &Request,
                                  &DataOffset);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    Item = Request;
    Item->WnodeHeader.Version = Version;
    Item->ItemId = DataItemId;
    Item->DataBlockOffset = DataOffset;
    Item->SizeDataItem = ValueBufferSize;
    CopyMemory((PUCHAR)Item + DataOffset, ValueBuffer, ValueBufferSize);

    Error = SendWmiRequest(IOCTL_WMI_WRITE_ITEM,
                           Item,
                           Item->WnodeHeader.BufferSize,
                           0,
                           &ReturnSize);

    HeapFree(GetProcessHeap(), 0, Item);
    return ReturnWmiError(Error);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiSetSingleItemA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCSTR InstanceName,
    _In_ ULONG DataItemId,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer)
{
    UNICODE_STRING Name;
    ULONG Error;

    Error = NameToUnicode(InstanceName, &Name);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    Error = WmiSetSingleItemW(DataBlockHandle,
                              Name.Buffer,
                              DataItemId,
                              Version,
                              ValueBufferSize,
                              ValueBuffer);
    RtlFreeUnicodeString(&Name);
    return ReturnWmiError(Error);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiExecuteMethodW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCWSTR InstanceName,
    _In_ ULONG MethodId,
    _In_ ULONG InputSize,
    _In_reads_bytes_opt_(InputSize) PVOID InputBuffer,
    _Inout_opt_ ULONG *OutputSize,
    _Out_writes_bytes_opt_(*OutputSize) PVOID OutputBuffer)
{
    ULONG DataOffset, Room, ResultSize, ReturnSize, Error;
    PWNODE_METHOD_ITEM Method;
    PVOID Request;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    if (!InstanceName ||
        (!InputBuffer && InputSize) ||
        (OutputBuffer && (!OutputSize || (*OutputSize > MAXLONG))))
    {
        return ReturnWmiError(ERROR_INVALID_PARAMETER);
    }

    Room = OutputBuffer ? *OutputSize : 0;
    Error = CreateInstanceRequest(DataBlockHandle,
                                  WNODE_FLAG_METHOD_ITEM,
                                  FIELD_OFFSET(WNODE_METHOD_ITEM, VariableData),
                                  InstanceName,
                                  max(Room, InputSize),
                                  &Request,
                                  &DataOffset);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    Method = Request;
    Method->WnodeHeader.BufferSize = DataOffset + InputSize;
    Method->MethodId = MethodId;
    Method->DataBlockOffset = DataOffset;
    Method->SizeDataBlock = InputSize;
    if (InputSize)
        CopyMemory((PUCHAR)Method + DataOffset, InputBuffer, InputSize);

    Error = SendWmiRequest(IOCTL_WMI_RUN_METHOD,
                           Method,
                           DataOffset + InputSize,
                           DataOffset + Room,
                           &ReturnSize);
    if (Error != ERROR_SUCCESS)
        goto Exit;

    if ((ReturnSize < ALIGN_UP_BY(sizeof(WNODE_TOO_SMALL), sizeof(ULONG64))) ||
        (ReturnSize < Method->WnodeHeader.BufferSize))
    {
        Error = ERROR_WMI_DP_FAILED;
        goto Exit;
    }

    if (Method->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL)
    {
        ResultSize = ((PWNODE_TOO_SMALL)Method)->SizeNeeded - DataOffset;
        Error = ERROR_INSUFFICIENT_BUFFER;
    }
    else
    {
        ResultSize = Method->SizeDataBlock;
        if (ResultSize > (OutputSize ? *OutputSize : 0))
            Error = ERROR_INSUFFICIENT_BUFFER;
        else if (OutputBuffer)
            CopyMemory(OutputBuffer, (PUCHAR)Method + Method->DataBlockOffset, ResultSize);
    }

    if (OutputSize)
        *OutputSize = ResultSize;

Exit:
    HeapFree(GetProcessHeap(), 0, Method);
    return ReturnWmiError(Error);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiExecuteMethodA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCSTR InstanceName,
    _In_ ULONG MethodId,
    _In_ ULONG InputSize,
    _In_reads_bytes_opt_(InputSize) PVOID InputBuffer,
    _Inout_opt_ ULONG *OutputSize,
    _Out_writes_bytes_opt_(*OutputSize) PVOID OutputBuffer)
{
    UNICODE_STRING Name;
    ULONG Error;

    Error = NameToUnicode(InstanceName, &Name);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    Error = WmiExecuteMethodW(DataBlockHandle,
                              Name.Buffer,
                              MethodId,
                              InputSize,
                              InputBuffer,
                              OutputSize,
                              OutputBuffer);
    RtlFreeUnicodeString(&Name);
    return ReturnWmiError(Error);
}

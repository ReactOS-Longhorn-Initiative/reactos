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

#define EVENT_BUFFER_SIZE 0x1000

static HANDLE WmiDevice;

typedef struct _EVENT_REGISTRATION
{
    LIST_ENTRY ListEntry;
    GUID Guid;
    NOTIFICATIONCALLBACK Callback;
    UINT_PTR Context;
    WMIHANDLE Block;
    ULONG Flags;
    ULONG LastEvent;
    BOOL IsAnsi;
} EVENT_REGISTRATION, *PEVENT_REGISTRATION;

/* The dispatch lock is held while callbacks run and is always taken first */
static CRITICAL_SECTION EventDispatchLock = { NULL, -1, 0, 0, 0, 0 };
static CRITICAL_SECTION RegistrationLock = { NULL, -1, 0, 0, 0, 0 };
static LIST_ENTRY RegistrationList = { &RegistrationList, &RegistrationList };
static HANDLE RegistrationsChanged;
static BOOL IsEventThreadRunning;
static ULONG CurrentEvent;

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

    if (RegistrationsChanged)
    {
        CloseHandle(RegistrationsChanged);
        RegistrationsChanged = NULL;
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
    HANDLE Device;
    ULONG Error;

    *ReturnSize = 0;

    Error = GetWmiDevice(&Device);
    if (Error != ERROR_SUCCESS)
        return Error;

    Overlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!Overlapped.hEvent)
        return GetLastError();

    do
    {
        Error = ERROR_SUCCESS;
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
    } while (Error == ERROR_WMI_TRY_AGAIN);

    CloseHandle(Overlapped.hEvent);
    return Error;
}

static
ULONG
OpenDataBlock(
    _In_ ULONG IoControlCode,
    _In_ const GUID *Guid,
    _In_ ULONG DesiredAccess,
    _Out_ PWMIHANDLE DataBlockHandle)
{
    WCHAR NameBuffer[RTL_NUMBER_OF(L"\\WmiGuid\\00000000-0000-0000-0000-000000000000")];
    OBJECT_ATTRIBUTES ObjectAttributes;
    WMI_OPEN_DATA_BLOCK_REQUEST OpenBlock;
    UNICODE_STRING ObjectName;
    ULONG ReturnSize, Error;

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
    ULONG IoControlCode, Error;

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

    Error = OpenDataBlock(IoControlCode, Guid, DesiredAccess, DataBlockHandle);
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

/**
 * @brief Converts the names of a chain, every provider adds its own node with its own names.
 */
static
ULONG
AllDataToAnsi(
    _Inout_ PWNODE_ALL_DATA Wnode)
{
    ULONG Error;

    for (;;)
    {
        Wnode->WnodeHeader.Flags |= WNODE_FLAG_ANSI_INSTANCENAMES;

        Error = InstanceNamesToAnsi(Wnode);
        if ((Error != ERROR_SUCCESS) || !Wnode->WnodeHeader.Linkage)
            return Error;

        Wnode = (PWNODE_ALL_DATA)((PUCHAR)Wnode + Wnode->WnodeHeader.Linkage);
    }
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
    ULONG Error;

    Error = WmiQueryAllDataW(DataBlockHandle, BufferSize, Buffer);
    if (Error != ERROR_SUCCESS)
        return Error;

    Error = AllDataToAnsi(Buffer);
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

/**
 * @brief Sends a request for several queries at once. Frees the request.
 */
static
ULONG
SendMultipleRequest(
    _In_ ULONG IoControlCode,
    _In_ PVOID Request,
    _In_ ULONG InputSize,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_(*BufferSize) PVOID Buffer)
{
    ULONG Size = max(*BufferSize, InputSize);
    ULONG ReturnSize, Error;
    PWNODE_HEADER Wnode;

    /* The answer replaces the request, and the kernel wants room for a too small node */
    Size = max(Size, sizeof(WNODE_TOO_SMALL));
    Wnode = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!Wnode)
    {
        HeapFree(GetProcessHeap(), 0, Request);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    CopyMemory(Wnode, Request, InputSize);
    HeapFree(GetProcessHeap(), 0, Request);

    Error = SendWmiRequest(IoControlCode, Wnode, InputSize, Size, &ReturnSize);
    if (Error == ERROR_SUCCESS)
    {
        if (Wnode->Flags & WNODE_FLAG_TOO_SMALL)
        {
            ReturnSize = ((PWNODE_TOO_SMALL)Wnode)->SizeNeeded;
            Error = ERROR_INSUFFICIENT_BUFFER;
        }
        else if (ReturnSize > *BufferSize)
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
    return Error;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiQueryAllDataMultipleW(
    _In_reads_(HandleCount) WMIHANDLE *HandleList,
    _In_ ULONG HandleCount,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_(*BufferSize) PVOID Buffer)
{
    PWMI_DATA_BLOCK_LIST Request;
    ULONG InputSize, i;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    if (!HandleCount || (HandleCount > WMIP_MAX_MULTIPLE_QUERIES))
        return ReturnWmiError(ERROR_INVALID_PARAMETER);

    InputSize = FIELD_OFFSET(WMI_DATA_BLOCK_LIST, Blocks[HandleCount]);
    Request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, InputSize);
    if (!Request)
        return ReturnWmiError(ERROR_NOT_ENOUGH_MEMORY);

    Request->HandleCount = HandleCount;
    for (i = 0; i < HandleCount; i++)
        Request->Blocks[i].Handle = HandleList[i];

    return ReturnWmiError(SendMultipleRequest(IOCTL_WMI_READ_DATA_BLOCKS,
                                              Request,
                                              InputSize,
                                              BufferSize,
                                              Buffer));
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiQueryAllDataMultipleA(
    _In_reads_(HandleCount) WMIHANDLE *HandleList,
    _In_ ULONG HandleCount,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_(*BufferSize) PVOID Buffer)
{
    ULONG Error;

    Error = WmiQueryAllDataMultipleW(HandleList, HandleCount, BufferSize, Buffer);
    if (Error != ERROR_SUCCESS)
        return Error;

    return ReturnWmiError(AllDataToAnsi(Buffer));
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiQuerySingleInstanceMultipleW(
    _In_reads_(HandleCount) PWMIHANDLE HandleList,
    _In_reads_(HandleCount) LPCWSTR *InstanceNames,
    _In_ ULONG HandleCount,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer)
{
    PWMI_READ_INSTANCES_REQUEST Request;
    ULONG InputSize, i;
    SIZE_T NameLength;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    if (!HandleCount || (HandleCount > WMIP_MAX_MULTIPLE_QUERIES))
        return ReturnWmiError(ERROR_INVALID_PARAMETER);

    InputSize = FIELD_OFFSET(WMI_READ_INSTANCES_REQUEST, Instances[HandleCount]);
    Request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, InputSize);
    if (!Request)
        return ReturnWmiError(ERROR_NOT_ENOUGH_MEMORY);

    /* The kernel reads the names from here */
    Request->InstanceCount = HandleCount;
    for (i = 0; i < HandleCount; i++)
    {
        NameLength = wcslen(InstanceNames[i]) * sizeof(WCHAR);
        if (NameLength > MAXUSHORT)
        {
            HeapFree(GetProcessHeap(), 0, Request);
            return ReturnWmiError(ERROR_INVALID_PARAMETER);
        }

        Request->Instances[i].Block = HandleList[i];
        Request->Instances[i].Name = (PWSTR)InstanceNames[i];
        Request->Instances[i].NameLength = (USHORT)NameLength;
        Request->Instances[i].MaximumNameLength = (USHORT)NameLength;
    }

    return ReturnWmiError(SendMultipleRequest(IOCTL_WMI_READ_INSTANCES,
                                              Request,
                                              InputSize,
                                              BufferSize,
                                              Buffer));
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiQuerySingleInstanceMultipleA(
    _In_reads_(HandleCount) PWMIHANDLE HandleList,
    _In_reads_(HandleCount) LPCSTR *InstanceNames,
    _In_ ULONG HandleCount,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer)
{
    PWNODE_SINGLE_INSTANCE Instance = Buffer;
    ULONG Error = ERROR_SUCCESS, i;
    UNICODE_STRING Name;
    PWSTR *Names;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    if (!HandleCount || (HandleCount > WMIP_MAX_MULTIPLE_QUERIES))
        return ReturnWmiError(ERROR_INVALID_PARAMETER);

    Names = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, HandleCount * sizeof(*Names));
    if (!Names)
        return ReturnWmiError(ERROR_NOT_ENOUGH_MEMORY);

    for (i = 0; (i < HandleCount) && (Error == ERROR_SUCCESS); i++)
    {
        Error = NameToUnicode(InstanceNames[i], &Name);
        if (Error == ERROR_SUCCESS)
            Names[i] = Name.Buffer;
    }

    if (Error == ERROR_SUCCESS)
    {
        Error = WmiQuerySingleInstanceMultipleW(HandleList,
                                                (LPCWSTR*)Names,
                                                HandleCount,
                                                BufferSize,
                                                Buffer);
    }

    while (Error == ERROR_SUCCESS)
    {
        Error = CountedNameToAnsi((PUSHORT)((PUCHAR)Instance + Instance->OffsetInstanceName));
        Instance->WnodeHeader.Flags |= WNODE_FLAG_ANSI_INSTANCENAMES;
        if (!Instance->WnodeHeader.Linkage)
            break;

        Instance = (PWNODE_SINGLE_INSTANCE)((PUCHAR)Instance + Instance->WnodeHeader.Linkage);
    }

    for (i = 0; i < HandleCount; i++)
    {
        RtlInitUnicodeString(&Name, Names[i]);
        RtlFreeUnicodeString(&Name);
    }

    HeapFree(GetProcessHeap(), 0, Names);
    return ReturnWmiError(Error);
}

/**
 * @brief Asks for the names that belong to the device behind a file. The caller frees them.
 */
static
ULONG
GetFileInstanceName(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ HANDLE FileHandle,
    _Outptr_ PWMI_FILE_INSTANCE_NAME *InstanceName)
{
    const ULONG InputSize = RTL_SIZEOF_THROUGH_FIELD(WMI_FILE_INSTANCE_NAME, NameLength);
    ULONG Size = InputSize + MAX_PATH * sizeof(WCHAR), ReturnSize, Error;
    PWMI_FILE_INSTANCE_NAME Request;

    for (;;)
    {
        Request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
        if (!Request)
            return ERROR_NOT_ENOUGH_MEMORY;

        Request->File = FileHandle;
        Request->Block = DataBlockHandle;
        Error = SendWmiRequest(IOCTL_WMI_FILE_TO_INSTANCE_NAME,
                               Request,
                               InputSize,
                               Size,
                               &ReturnSize);
        if ((Error != ERROR_SUCCESS) || (ReturnSize != sizeof(Request->SizeNeeded)))
            break;

        Size = Request->SizeNeeded;
        HeapFree(GetProcessHeap(), 0, Request);
    }

    if ((Error == ERROR_SUCCESS) &&
        ((ReturnSize < InputSize) || (ReturnSize - InputSize < Request->NameLength)))
    {
        Error = ERROR_WMI_DP_FAILED;
    }

    if (Error != ERROR_SUCCESS)
    {
        HeapFree(GetProcessHeap(), 0, Request);
        return Error;
    }

    *InstanceName = Request;
    return ERROR_SUCCESS;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiFileHandleToInstanceNameW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ HANDLE FileHandle,
    _Inout_ PULONG NumberCharacters,
    _Out_writes_(*NumberCharacters) WCHAR *InstanceNames)
{
    PWMI_FILE_INSTANCE_NAME Request;
    ULONG Error, Room, Length;
    WCHAR Suffix[12];

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    Error = GetFileInstanceName(DataBlockHandle, FileHandle, &Request);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    _snwprintf(Suffix, RTL_NUMBER_OF(Suffix), L"_%lu", Request->BaseIndex);

    /* If the buffer is short, only the number of characters tells that. This is not an error */
    Room = *NumberCharacters;
    Length = (ULONG)(wcslen(Request->Name) + wcslen(Suffix));
    *NumberCharacters = Length + 3;
    if (Room >= *NumberCharacters)
    {
        wcscpy(InstanceNames, Request->Name);
        wcscat(InstanceNames, Suffix);
        InstanceNames[Length + 1] = UNICODE_NULL;
    }

    HeapFree(GetProcessHeap(), 0, Request);
    return ReturnWmiError(ERROR_SUCCESS);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiFileHandleToInstanceNameA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ HANDLE FileHandle,
    _Inout_ PULONG NumberCharacters,
    _Out_writes_(*NumberCharacters) CHAR *InstanceNames)
{
    PWMI_FILE_INSTANCE_NAME Request;
    ULONG Error, Room, Length;
    CHAR Suffix[12];

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    Error = GetFileInstanceName(DataBlockHandle, FileHandle, &Request);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    sprintf(Suffix, "_%lu", Request->BaseIndex);

    Room = *NumberCharacters;
    Length = WideCharToMultiByte(CP_ACP, 0, Request->Name, -1, NULL, 0, NULL, NULL) - 1;
    *NumberCharacters = Length + (ULONG)strlen(Suffix) + 2;
    if (Room < *NumberCharacters)
    {
        Error = ERROR_INSUFFICIENT_BUFFER;
    }
    else
    {
        WideCharToMultiByte(CP_ACP, 0, Request->Name, -1, InstanceNames, Room, NULL, NULL);
        strcat(InstanceNames, Suffix);
        InstanceNames[*NumberCharacters - 1] = ANSI_NULL;
    }

    HeapFree(GetProcessHeap(), 0, Request);
    return ReturnWmiError(Error);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiDevInstToInstanceNameW(
    _Out_writes_opt_(InstanceNameLength) PWSTR InstanceName,
    _In_ ULONG InstanceNameLength,
    _In_ PWSTR DevInst,
    _In_ ULONG InstanceIndex)
{
    WCHAR Suffix[13];
    ULONG Length;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    _snwprintf(Suffix, RTL_NUMBER_OF(Suffix), L"_%ld", InstanceIndex);
    Length = (ULONG)(wcslen(DevInst) + wcslen(Suffix)) + 1;
    if (InstanceName && (InstanceNameLength >= Length))
    {
        wcscpy(InstanceName, DevInst);
        wcscat(InstanceName, Suffix);
    }

    return Length;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiDevInstToInstanceNameA(
    _Out_writes_opt_(InstanceNameLength) PSTR InstanceName,
    _In_ ULONG InstanceNameLength,
    _In_ PSTR DevInst,
    _In_ ULONG InstanceIndex)
{
    CHAR Suffix[13];
    ULONG Length;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);

    sprintf(Suffix, "_%ld", InstanceIndex);
    Length = (ULONG)(strlen(DevInst) + strlen(Suffix)) + 1;
    if (InstanceName && (InstanceNameLength >= Length))
    {
        strcpy(InstanceName, DevInst);
        strcat(InstanceName, Suffix);
    }

    return Length;
}

/**
 * @brief Converts the instance names of an event to ANSI.
 */
static
VOID
EventToAnsi(
    _Inout_ PWNODE_HEADER Wnode)
{
    static const ULONG NameFlags =
        WNODE_FLAG_SINGLE_INSTANCE | WNODE_FLAG_SINGLE_ITEM | WNODE_FLAG_METHOD_ITEM;
    ULONG NameOffset;

    if (Wnode->Flags & WNODE_FLAG_ALL_DATA)
    {
        InstanceNamesToAnsi((PWNODE_ALL_DATA)Wnode);
    }
    else if (Wnode->Flags & NameFlags)
    {
        NameOffset = ((PWNODE_SINGLE_INSTANCE)Wnode)->OffsetInstanceName;
        if (NameOffset)
            CountedNameToAnsi((PUSHORT)((PUCHAR)Wnode + NameOffset));
    }

    Wnode->Flags |= WNODE_FLAG_ANSI_INSTANCENAMES;
}

/**
 * @brief Calls all registrations for an event that want the names in the given format.
 *
 * The list may change during a callback, so every step starts from its head.
 */
static
BOOL
CallRegistrations(
    _In_ PWNODE_HEADER Wnode,
    _In_ BOOL IsAnsi)
{
    PEVENT_REGISTRATION Registration;
    NOTIFICATIONCALLBACK Callback;
    BOOL IsOtherFormatWanted;
    PLIST_ENTRY Entry;
    UINT_PTR Context;

    do
    {
        Callback = NULL;
        Context = 0;
        IsOtherFormatWanted = FALSE;

        EnterCriticalSection(&RegistrationLock);
        for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
        {
            Registration = CONTAINING_RECORD(Entry, EVENT_REGISTRATION, ListEntry);
            if ((Registration->LastEvent == CurrentEvent) ||
                !(Registration->Flags & NOTIFICATION_CALLBACK_DIRECT) ||
                !IsEqualGUID(&Registration->Guid, &Wnode->Guid))
            {
                continue;
            }

            if (Registration->IsAnsi != IsAnsi)
            {
                IsOtherFormatWanted = TRUE;
                continue;
            }

            Registration->LastEvent = CurrentEvent;
            Callback = Registration->Callback;
            Context = Registration->Context;
            break;
        }
        LeaveCriticalSection(&RegistrationLock);

        if (Callback)
            Callback(Wnode, Context);
    } while (Callback);

    return IsOtherFormatWanted;
}

static
VOID
DispatchEvents(
    _Inout_ PWNODE_HEADER Wnode)
{
    ULONG NextOffset;

    EnterCriticalSection(&EventDispatchLock);

    for (;;)
    {
        NextOffset = Wnode->Linkage;
        Wnode->Linkage = 0;

        EnterCriticalSection(&RegistrationLock);
        CurrentEvent++;
        LeaveCriticalSection(&RegistrationLock);

        if (CallRegistrations(Wnode, FALSE))
        {
            EventToAnsi(Wnode);
            CallRegistrations(Wnode, TRUE);
        }

        if (!NextOffset)
            break;

        Wnode = (PWNODE_HEADER)((PUCHAR)Wnode + NextOffset);
    }

    LeaveCriticalSection(&EventDispatchLock);
}

/**
 * @brief Finds a registration for some events. All for the same events share one handle.
 */
_Requires_lock_held_(RegistrationLock)
static
PEVENT_REGISTRATION
FindRegistration(
    _In_ const GUID *Guid,
    _In_opt_ NOTIFICATIONCALLBACK Callback,
    _In_ BOOL IsAnyCallback,
    _Out_opt_ PULONG Count)
{
    PEVENT_REGISTRATION Registration, Found = NULL;
    PLIST_ENTRY Entry;
    ULONG Matches = 0;

    for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, EVENT_REGISTRATION, ListEntry);
        if (!IsEqualGUID(&Registration->Guid, Guid))
            continue;

        Matches++;
        if (!Found && (IsAnyCallback || (Registration->Callback == Callback)))
            Found = Registration;
    }

    if (Count)
        *Count = Matches;

    return Found;
}

/**
 * @brief Allocates a request to wait for the events of all registrations.
 */
_Requires_lock_held_(RegistrationLock)
static
PWMI_DATA_BLOCK_LIST
CreateRegistrationRequest(
    _Inout_ PULONG BufferSize,
    _Out_ PULONG InputSize)
{
    PWMI_DATA_BLOCK_LIST Request;
    PEVENT_REGISTRATION Registration;
    PLIST_ENTRY Entry;
    ULONG Count = 0;

    for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
        Count++;

    *InputSize = FIELD_OFFSET(WMI_DATA_BLOCK_LIST, Blocks) +
                 Count * sizeof(Request->Blocks[0]);
    *BufferSize = max(*BufferSize, *InputSize);

    Request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, *BufferSize);
    if (!Request)
        return NULL;

    /* The kernel ignores handles that it already got */
    for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, EVENT_REGISTRATION, ListEntry);
        Request->Blocks[Request->HandleCount++].Handle = Registration->Block;
    }

    return Request;
}

/**
 * @brief Waits for events until the last registration is gone.
 */
static
DWORD
WINAPI
EventThread(
    _In_ PVOID Parameter)
{
    ULONG BufferSize = EVENT_BUFFER_SIZE, InputSize, ReturnSize, Error;
    PWMI_DATA_BLOCK_LIST Request;
    OVERLAPPED Overlapped = { 0 };
    HANDLE WaitHandles[2];
    HANDLE Device;

    Overlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    WaitHandles[0] = Overlapped.hEvent;
    WaitHandles[1] = RegistrationsChanged;

    for (;;)
    {
        EnterCriticalSection(&RegistrationLock);

        if (IsListEmpty(&RegistrationList) || !Overlapped.hEvent)
        {
            IsEventThreadRunning = FALSE;
            LeaveCriticalSection(&RegistrationLock);
            break;
        }

        /* Under the lock, so nobody closes the handles before the kernel has seen them */
        ResetEvent(RegistrationsChanged);
        ReturnSize = 0;
        Request = CreateRegistrationRequest(&BufferSize, &InputSize);
        Error = Request ? GetWmiDevice(&Device) : ERROR_NOT_ENOUGH_MEMORY;
        if ((Error == ERROR_SUCCESS) &&
            !DeviceIoControl(Device,
                             IOCTL_WMI_WAIT_FOR_EVENTS,
                             Request,
                             InputSize,
                             Request,
                             BufferSize,
                             &ReturnSize,
                             &Overlapped))
        {
            Error = GetLastError();
        }

        LeaveCriticalSection(&RegistrationLock);

        if (Error == ERROR_IO_PENDING)
        {
            Error = ERROR_SUCCESS;
            if (WaitForMultipleObjects(2, WaitHandles, FALSE, INFINITE) != WAIT_OBJECT_0)
                CancelIo(Device);

            if (!GetOverlappedResult(Device, &Overlapped, &ReturnSize, TRUE))
                Error = GetLastError();
        }

        if (Error == ERROR_SUCCESS)
        {
            if (((PWNODE_HEADER)Request)->Flags & WNODE_FLAG_TOO_SMALL)
                BufferSize = ((PWNODE_TOO_SMALL)Request)->SizeNeeded;
            else
                DispatchEvents((PWNODE_HEADER)Request);
        }
        else if (Error != ERROR_OPERATION_ABORTED)
        {
            /* The same request would only fail again */
            WaitForSingleObject(RegistrationsChanged, INFINITE);
        }

        if (Request)
            HeapFree(GetProcessHeap(), 0, Request);
    }

    if (Overlapped.hEvent)
        CloseHandle(Overlapped.hEvent);

    FreeLibraryAndExitThread(Parameter, 0);
}

/**
 * @brief Has the event thread wait for the current registrations, starts it if necessary.
 */
_Requires_lock_held_(RegistrationLock)
static
ULONG
UpdateEventThread(VOID)
{
    HMODULE Module;
    HANDLE Thread;
    ULONG Error;

    if (IsEventThreadRunning)
    {
        SetEvent(RegistrationsChanged);
        return ERROR_SUCCESS;
    }

    if (!RegistrationsChanged)
    {
        RegistrationsChanged = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (!RegistrationsChanged)
            return GetLastError();
    }

    /* The thread keeps the library loaded */
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            (PCWSTR)EventThread,
                            &Module))
    {
        return GetLastError();
    }

    Thread = CreateThread(NULL, 0, EventThread, Module, 0, NULL);
    if (!Thread)
    {
        Error = GetLastError();
        FreeLibrary(Module);
        return Error;
    }

    CloseHandle(Thread);
    IsEventThreadRunning = TRUE;
    return ERROR_SUCCESS;
}

static
ULONG
AddRegistration(
    _In_ const GUID *Guid,
    _In_opt_ NOTIFICATIONCALLBACK Callback,
    _In_ UINT_PTR Context,
    _In_ ULONG Flags,
    _In_ BOOL IsAnsi)
{
    PEVENT_REGISTRATION Registration, Other;
    WMIHANDLE Block;
    ULONG Error;

    Error = OpenDataBlock(IOCTL_WMI_OPEN_DATA_BLOCK_FOR_EVENTS, Guid, WMIGUID_NOTIFICATION, &Block);
    if (Error != ERROR_SUCCESS)
        return Error;

    Registration = HeapAlloc(GetProcessHeap(), 0, sizeof(*Registration));
    if (!Registration)
    {
        CloseHandle(Block);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    Registration->Guid = *Guid;
    Registration->Callback = Callback;
    Registration->Context = Context;
    Registration->Block = Block;
    Registration->Flags = Flags;
    Registration->IsAnsi = IsAnsi;

    EnterCriticalSection(&RegistrationLock);

    Other = FindRegistration(Guid, NULL, TRUE, NULL);
    if (Other)
    {
        if (FindRegistration(Guid, Callback, FALSE, NULL))
            Error = ERROR_WMI_ALREADY_ENABLED;
        else
            Registration->Block = Other->Block;
    }

    if (Error == ERROR_SUCCESS)
    {
        Registration->LastEvent = CurrentEvent;
        InsertTailList(&RegistrationList, &Registration->ListEntry);

        if (!Other)
            Error = UpdateEventThread();
        if (Error != ERROR_SUCCESS)
            RemoveEntryList(&Registration->ListEntry);
    }

    LeaveCriticalSection(&RegistrationLock);

    if (Error != ERROR_SUCCESS)
        HeapFree(GetProcessHeap(), 0, Registration);
    if (Other || (Error != ERROR_SUCCESS))
        CloseHandle(Block);

    return Error;
}

static
ULONG
RemoveRegistration(
    _In_ const GUID *Guid,
    _In_opt_ NOTIFICATIONCALLBACK Callback)
{
    PEVENT_REGISTRATION Registration;
    ULONG Count;

    EnterCriticalSection(&RegistrationLock);

    /* The callback only matters if there is a choice */
    Registration = FindRegistration(Guid, NULL, TRUE, &Count);
    if (Count > 1)
        Registration = FindRegistration(Guid, Callback, FALSE, NULL);

    if (Registration)
    {
        RemoveEntryList(&Registration->ListEntry);
        if (Count == 1)
        {
            UpdateEventThread();
            CloseHandle(Registration->Block);
        }
    }

    LeaveCriticalSection(&RegistrationLock);

    if (!Registration)
        return ERROR_WMI_ALREADY_DISABLED;

    /* Wait for callbacks that are still running, unless this is one */
    EnterCriticalSection(&EventDispatchLock);
    LeaveCriticalSection(&EventDispatchLock);

    HeapFree(GetProcessHeap(), 0, Registration);
    return ERROR_SUCCESS;
}

static
ULONG
ChangeRegistration(
    _In_opt_ const GUID *Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags,
    _In_ BOOL IsAnsi)
{
    WMIHANDLE Block;
    ULONG Error;

    if (RtlDllShutdownInProgress())
        return ERROR_PROCESS_ABORTED;

    if (!Guid)
        return ERROR_INVALID_PARAMETER;

    if (Flags == NOTIFICATION_CHECK_ACCESS)
    {
        Error = OpenDataBlock(IOCTL_WMI_OPEN_DATA_BLOCK, Guid, WMIGUID_NOTIFICATION, &Block);
        if (Error == ERROR_SUCCESS)
            CloseHandle(Block);
        return Error;
    }

    if (Flags & NOTIFICATION_TRACE_FLAG)
        return ERROR_INVALID_PARAMETER;

    if (!Enable)
        return RemoveRegistration(Guid, DeliveryInfo);

    if ((Flags & ~NOTIFICATION_CALLBACK_DIRECT) ||
        ((Flags & NOTIFICATION_CALLBACK_DIRECT) && !DeliveryInfo))
    {
        return ERROR_INVALID_PARAMETER;
    }

    return AddRegistration(Guid, DeliveryInfo, DeliveryContext, Flags, IsAnsi);
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiNotificationRegistrationW(
    _In_ LPGUID Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags)
{
    return ReturnWmiError(ChangeRegistration(Guid,
                                             Enable,
                                             DeliveryInfo,
                                             DeliveryContext,
                                             Flags,
                                             FALSE));
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiNotificationRegistrationA(
    _In_ LPGUID Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags)
{
    return ReturnWmiError(ChangeRegistration(Guid,
                                             Enable,
                                             DeliveryInfo,
                                             DeliveryContext,
                                             Flags,
                                             TRUE));
}

/**
 * @brief Waits until there are events for some data blocks and gives them to the callback.
 */
static
ULONG
ReceiveEvents(
    _In_ ULONG HandleCount,
    _In_reads_(HandleCount) HANDLE *HandleList,
    _In_ NOTIFICATIONCALLBACK Callback,
    _In_ ULONG_PTR DeliveryContext,
    _In_ BOOL IsAnsi)
{
    ULONG BufferSize = EVENT_BUFFER_SIZE, InputSize, ReturnSize, NextOffset, i, Error;
    PWMI_DATA_BLOCK_LIST Request;
    PWNODE_HEADER Wnode;

    if (RtlDllShutdownInProgress())
        return ERROR_PROCESS_ABORTED;

    if (!HandleCount)
        return ERROR_INVALID_PARAMETER;

    if (HandleCount > MAXLONG / sizeof(Request->Blocks[0]) - 1)
        return ERROR_NOT_ENOUGH_MEMORY;

    InputSize = FIELD_OFFSET(WMI_DATA_BLOCK_LIST, Blocks) +
                HandleCount * sizeof(Request->Blocks[0]);

    for (;;)
    {
        BufferSize = max(BufferSize, InputSize);
        Request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, BufferSize);
        if (!Request)
            return ERROR_NOT_ENOUGH_MEMORY;

        Request->HandleCount = HandleCount;
        for (i = 0; i < HandleCount; i++)
            Request->Blocks[i].Handle = HandleList[i];

        Error = SendWmiRequest(IOCTL_WMI_WAIT_FOR_EVENTS,
                               Request,
                               InputSize,
                               BufferSize,
                               &ReturnSize);
        Wnode = (PWNODE_HEADER)Request;
        if ((Error != ERROR_SUCCESS) || !(Wnode->Flags & WNODE_FLAG_TOO_SMALL))
            break;

        BufferSize = ((PWNODE_TOO_SMALL)Wnode)->SizeNeeded;
        HeapFree(GetProcessHeap(), 0, Request);
    }

    while (Error == ERROR_SUCCESS)
    {
        NextOffset = Wnode->Linkage;
        Wnode->Linkage = 0;

        if (IsAnsi)
            EventToAnsi(Wnode);
        Callback(Wnode, DeliveryContext);

        if (!NextOffset)
            break;

        Wnode = (PWNODE_HEADER)((PUCHAR)Wnode + NextOffset);
    }

    HeapFree(GetProcessHeap(), 0, Request);
    return Error;
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiReceiveNotificationsW(
    _In_ ULONG HandleCount,
    _In_reads_(HandleCount) HANDLE *HandleList,
    _In_ NOTIFICATIONCALLBACK Callback,
    _In_ ULONG_PTR DeliveryContext)
{
    return ReturnWmiError(ReceiveEvents(HandleCount, HandleList, Callback, DeliveryContext, FALSE));
}

/*
 * @implemented
 */
ULONG
WINAPI
WmiReceiveNotificationsA(
    _In_ ULONG HandleCount,
    _In_reads_(HandleCount) HANDLE *HandleList,
    _In_ NOTIFICATIONCALLBACK Callback,
    _In_ ULONG_PTR DeliveryContext)
{
    return ReturnWmiError(ReceiveEvents(HandleCount, HandleList, Callback, DeliveryContext, TRUE));
}

/**
 * @brief Lists the GUIDs of all data blocks and events. A short list gets as many as fit.
 *
 * @return ERROR_MORE_DATA if there are more, *GuidCount then is the count of all of them.
 */
ULONG
WINAPI
WmiEnumerateGuids(
    _Out_writes_opt_(*GuidCount) LPGUID GuidList,
    _Inout_ PULONG GuidCount)
{
    ULONG BufferSize, ReturnSize, Error, i;
    PWMI_GUID_LIST List;

    if (!GuidList && *GuidCount)
        return ReturnWmiError(ERROR_INVALID_PARAMETER);

    BufferSize = FIELD_OFFSET(WMI_GUID_LIST, Entries) + *GuidCount * sizeof(*List->Entries);
    List = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, BufferSize);
    if (!List)
        return ReturnWmiError(ERROR_NOT_ENOUGH_MEMORY);

    Error = SendWmiRequest(IOCTL_WMI_LIST_DATA_BLOCKS, List, BufferSize, BufferSize, &ReturnSize);
    if (Error != ERROR_SUCCESS)
        goto Exit;

    if ((ReturnSize < FIELD_OFFSET(WMI_GUID_LIST, Entries)) ||
        (ReturnSize > BufferSize) ||
        (List->ReturnedCount > *GuidCount) ||
        (List->ReturnedCount >
         (ReturnSize - FIELD_OFFSET(WMI_GUID_LIST, Entries)) / sizeof(*List->Entries)))
    {
        Error = ERROR_WMI_DP_FAILED;
        goto Exit;
    }

    for (i = 0; i < List->ReturnedCount; i++)
        GuidList[i] = List->Entries[i].Guid;

    *GuidCount = List->TotalCount;
    if (List->ReturnedCount != List->TotalCount)
        Error = ERROR_MORE_DATA;

Exit:
    HeapFree(GetProcessHeap(), 0, List);
    return ReturnWmiError(Error);
}

/**
 * @brief Tells if a data block is expensive to collect. Windows leaves the other fields alone.
 */
ULONG
WINAPI
WmiQueryGuidInformation(
    _In_ WMIHANDLE GuidHandle,
    _Out_ PWMIGUIDINFORMATION GuidInfo)
{
    WMI_DESCRIBE_DATA_BLOCK Request = { { 0 } };
    ULONG ReturnSize, Error;

    Request.Block = GuidHandle;
    Error = SendWmiRequest(IOCTL_WMI_DESCRIBE_DATA_BLOCK,
                           &Request,
                           sizeof(Request),
                           sizeof(Request),
                           &ReturnSize);
    if ((Error == ERROR_SUCCESS) && (ReturnSize != sizeof(Request)))
        Error = ERROR_WMI_DP_FAILED;
    if (Error == ERROR_SUCCESS)
        GuidInfo->IsExpensive = Request.IsExpensive;

    return ReturnWmiError(Error);
}

VOID
WINAPI
WmiFreeBuffer(
    _In_ PVOID Buffer)
{
    if (Buffer)
        HeapFree(GetProcessHeap(), 0, Buffer);
}

/**
 * @brief Asks the kernel for the MOF resources of all drivers, the caller frees the list.
 */
static
ULONG
GetMofList(
    _Outptr_ PWMI_MOF_SOURCES *List,
    _Out_ PULONG ListSize)
{
    ULONG BufferSize = 0x2000, Error;
    PWMI_MOF_SOURCES NewList;

    for (;;)
    {
        NewList = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, BufferSize);
        if (!NewList)
            return ERROR_NOT_ENOUGH_MEMORY;

        Error = SendWmiRequest(IOCTL_WMI_LIST_MOF_RESOURCES, NewList, 0, BufferSize, ListSize);
        if ((Error != ERROR_SUCCESS) ||
            (*ListSize != sizeof(NewList->SizeNeeded)) ||
            (NewList->SizeNeeded <= BufferSize))
        {
            break;
        }

        /* Drivers can come at any time, so even this may not be enough */
        BufferSize = NewList->SizeNeeded;
        HeapFree(GetProcessHeap(), 0, NewList);
    }

    if ((Error == ERROR_SUCCESS) &&
        ((*ListSize < sizeof(*NewList)) ||
         (NewList->Count > (*ListSize - FIELD_OFFSET(WMI_MOF_SOURCES, Entries)) /
                           sizeof(NewList->Entries[0]))))
    {
        Error = ERROR_INVALID_PARAMETER;
    }

    if (Error != ERROR_SUCCESS)
    {
        HeapFree(GetProcessHeap(), 0, NewList);
        return Error;
    }

    *List = NewList;
    return ERROR_SUCCESS;
}

/**
 * @brief Finds the file that has the MOF resource of a service.
 *
 * MofImagePath takes precedence, because the resource may be in another file than the driver.
 */
static
BOOL
GetMofImagePath(
    _In_ PCWSTR ServiceKey,
    _Out_writes_(MAX_PATH) PWSTR ImagePath)
{
    static const WCHAR ServicesKey[] = L"System\\CurrentControlSet\\Services\\";
    static const WCHAR SystemRoot[] = L"\\SystemRoot\\";
    PCWSTR Name, Path = NULL, Prefix = L"", Suffix = L"";
    WCHAR KeyName[MAX_PATH], Value[MAX_PATH], Unexpanded[MAX_PATH];
    ULONG Error, Size, Type;
    HKEY Key;

    Name = wcsrchr(ServiceKey, L'\\');
    if (!Name)
        return FALSE;
    Name++;

    _snwprintf(KeyName, _countof(KeyName), L"%s%s", ServicesKey, Name);
    KeyName[_countof(KeyName) - 1] = UNICODE_NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, KeyName, 0, KEY_QUERY_VALUE, &Key) == ERROR_SUCCESS)
    {
        Size = sizeof(Value) - sizeof(UNICODE_NULL);
        Error = RegQueryValueExW(Key, L"MofImagePath", NULL, &Type, (PBYTE)Value, &Size);
        if (Error != ERROR_SUCCESS)
        {
            Size = sizeof(Value) - sizeof(UNICODE_NULL);
            Error = RegQueryValueExW(Key, L"ImagePath", NULL, &Type, (PBYTE)Value, &Size);
        }
        RegCloseKey(Key);

        if ((Error == ERROR_SUCCESS) &&
            ((Type == REG_SZ) || (Type == REG_EXPAND_SZ)) &&
            (Size >= 2 * sizeof(WCHAR)))
        {
            Value[Size / sizeof(WCHAR)] = UNICODE_NULL;
            Path = Value;
        }
    }

    if (!Path)
    {
        Prefix = L"%SystemRoot%\\System32\\Drivers\\";
        Path = Name;
        Suffix = L".SYS";
    }
    else if (!_wcsnicmp(Path, SystemRoot, _countof(SystemRoot) - 1))
    {
        Prefix = L"%SystemRoot%\\";
        Path += _countof(SystemRoot) - 1;
    }
    else if (!wcsncmp(Path, L"\\??\\", 4))
    {
        Path += 4;
    }
    else if ((Path[0] != L'%') && (Path[1] != L':'))
    {
        Prefix = L"%SystemRoot%\\";
    }

    _snwprintf(Unexpanded, _countof(Unexpanded), L"%s%s%s", Prefix, Path, Suffix);
    Unexpanded[_countof(Unexpanded) - 1] = UNICODE_NULL;

    Size = ExpandEnvironmentStringsW(Unexpanded, ImagePath, MAX_PATH);
    return Size && (Size <= MAX_PATH);
}

/**
 * @brief Lists the MOF resources of drivers, the caller frees them with WmiFreeBuffer.
 */
ULONG
WINAPI
WmiMofEnumerateResourcesW(
    _In_ MOFHANDLE MofResourceHandle,
    _Out_ ULONG *MofResourceCount,
    _Outptr_result_buffer_(*MofResourceCount) PMOFRESOURCEINFOW *MofResourceInfo)
{
    ULONG ListSize, Error, StringSize, Count = 0, i;
    PMOFRESOURCEINFOW Resources;
    PCWSTR Path, Name;
    PWMI_MOF_SOURCES List;
    PWSTR Strings;

    if (RtlDllShutdownInProgress())
        return ReturnWmiError(ERROR_PROCESS_ABORTED);
    if (MofResourceHandle)
        return ReturnWmiError(ERROR_INVALID_PARAMETER);

    *MofResourceInfo = NULL;

    Error = GetMofList(&List, &ListSize);
    if (Error != ERROR_SUCCESS)
        return ReturnWmiError(Error);

    /* The names together are never longer than the list */
    StringSize = ListSize + List->Count * MAX_PATH * sizeof(WCHAR);
    Resources = HeapAlloc(GetProcessHeap(),
                          HEAP_ZERO_MEMORY,
                          List->Count * sizeof(*Resources) + StringSize);
    if (!Resources)
    {
        HeapFree(GetProcessHeap(), 0, List);
        return ReturnWmiError(ERROR_NOT_ENOUGH_MEMORY);
    }

    Strings = (PWSTR)&Resources[List->Count];
    for (i = 0; i < List->Count; i++)
    {
        Path = (PCWSTR)((PUCHAR)List + List->Entries[i].PathOffset);
        Name = (PCWSTR)((PUCHAR)List + List->Entries[i].NameOffset);
        if (!*Name)
            continue;

        if (List->Entries[i].Flags & WMI_MOF_IS_IMAGE_PATH)
            lstrcpynW(Strings, Path, MAX_PATH);
        else if (!GetMofImagePath(Path, Strings))
            continue;

        Resources[Count].ImagePath = Strings;
        Strings += wcslen(Strings) + 1;
        Resources[Count].ResourceName = Strings;
        wcscpy(Strings, Name);
        Strings += wcslen(Strings) + 1;
        Count++;
    }

    HeapFree(GetProcessHeap(), 0, List);
    *MofResourceCount = Count;
    *MofResourceInfo = Resources;
    return ReturnWmiError(ERROR_SUCCESS);
}

ULONG
WINAPI
WmiMofEnumerateResourcesA(
    _In_ MOFHANDLE MofResourceHandle,
    _Out_ ULONG *MofResourceCount,
    _Outptr_result_buffer_(*MofResourceCount) PMOFRESOURCEINFOA *MofResourceInfo)
{
    PMOFRESOURCEINFOW Resources;
    PMOFRESOURCEINFOA AnsiResources;
    ULONG Error, Count, Size, i;
    PSTR Strings;

    Error = WmiMofEnumerateResourcesW(MofResourceHandle, &Count, &Resources);
    if (Error != ERROR_SUCCESS)
        return Error;

    Size = Count * sizeof(*AnsiResources);
    for (i = 0; i < Count; i++)
    {
        Size += WideCharToMultiByte(CP_ACP, 0, Resources[i].ImagePath, -1, NULL, 0, NULL, NULL);
        Size += WideCharToMultiByte(CP_ACP, 0, Resources[i].ResourceName, -1, NULL, 0, NULL, NULL);
    }

    AnsiResources = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!AnsiResources)
    {
        WmiFreeBuffer(Resources);
        return ReturnWmiError(ERROR_NOT_ENOUGH_MEMORY);
    }

    Strings = (PSTR)&AnsiResources[Count];
    Size -= Count * sizeof(*AnsiResources);
    for (i = 0; i < Count; i++)
    {
        AnsiResources[i].ImagePath = Strings;
        WideCharToMultiByte(CP_ACP, 0, Resources[i].ImagePath, -1, Strings, Size, NULL, NULL);
        Size -= (ULONG)strlen(Strings) + 1;
        Strings += strlen(Strings) + 1;

        AnsiResources[i].ResourceName = Strings;
        WideCharToMultiByte(CP_ACP, 0, Resources[i].ResourceName, -1, Strings, Size, NULL, NULL);
        Size -= (ULONG)strlen(Strings) + 1;
        Strings += strlen(Strings) + 1;
    }

    WmiFreeBuffer(Resources);
    *MofResourceCount = Count;
    *MofResourceInfo = AnsiResources;
    return ReturnWmiError(ERROR_SUCCESS);
}

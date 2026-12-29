/*
 * PROJECT:         ReactOS Kernel
 * LICENSE:         GPL - See COPYING in the top level directory
 * FILE:            ntoskrnl/wmi/wmi.c
 * PURPOSE:         I/O Windows Management Instrumentation (WMI) Support
 * PROGRAMMERS:     Alex Ionescu (alex.ionescu@reactos.org)
 */

/* INCLUDES *****************************************************************/

#include <ntoskrnl.h>
#define INITGUID
#include <wmiguid.h>
#include <wmidata.h>
#include <wmistr.h>
#define _WMIKM_
#include <evntrace.h>
#include <ntstrsafe.h>

#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

typedef enum _WMI_CLOCK_TYPE
{
    WMICT_DEFAULT,
    WMICT_SYSTEMTIME,
    WMICT_PERFCOUNTER,
    WMICT_PROCESS,
    WMICT_THREAD,
    WMICT_CPUCYCLE
} WMI_CLOCK_TYPE;

/* Drivers with the same data block use this to number their instances */
typedef struct _WMIP_INSTANCE_COUNTER
{
    LIST_ENTRY ListEntry;
    GUID Guid;
    ULONG NextId;
} WMIP_INSTANCE_COUNTER, *PWMIP_INSTANCE_COUNTER;

static FAST_MUTEX InstanceCounterLock;
static LIST_ENTRY InstanceCounterList = { &InstanceCounterList, &InstanceCounterList };

/* FUNCTIONS *****************************************************************/

BOOLEAN
NTAPI
WmiInitialize(
    VOID)
{
    UNICODE_STRING DriverName = RTL_CONSTANT_STRING(L"\\Driver\\WMIxWDM");
    NTSTATUS Status;

    /* Initialize the GUID object type */
    Status = WmipInitializeGuidObjectType();
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WmipInitializeGuidObjectType() failed: 0x%lx\n", Status);
        return FALSE;
    }

    ExInitializeFastMutex(&InstanceCounterLock);
    WmipInitializeProviders();
    WmipInitializeTracing();
    WmipInitializeMofSources();
    WmipInitializeEvents();

    /* Create the WMI driver */
    Status = IoCreateDriver(&DriverName, WmipDriverEntry);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("Failed to create WMI driver: 0x%lx\n", Status);
        return FALSE;
    }

    return TRUE;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIRegistrationControl(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_ ULONG Action)
{
    BOOLEAN IsCallback = BooleanFlagOn(Action, WMIP_ACTION_CALLBACK);
    NTSTATUS Status;

    if (!WmipDataDevice)
        return STATUS_UNSUCCESSFUL;

    Action &= ~WMIP_ACTION_CALLBACK;

    /* FIXME: Tell trace providers about the kernel logger */
    if (Action & WMIREG_FLAG_TRACE_PROVIDER)
        Action &= ~(WMIREG_FLAG_TRACE_PROVIDER | WMIREG_FLAG_TRACE_NOTIFY_MASK);

    switch (Action)
    {
        case WMIREG_ACTION_REGISTER:
            return WmipAttachProvider(DeviceObject, IsCallback);

        case WMIREG_ACTION_DEREGISTER:
            return WmipDetachProvider(DeviceObject);

        case WMIREG_ACTION_REREGISTER:
            Status = WmipDetachProvider(DeviceObject);
            if (!NT_SUCCESS(Status))
                return Status;

            return WmipAttachProvider(DeviceObject, IsCallback);

        case WMIREG_ACTION_UPDATE_GUIDS:
            return WmipUpdateProvider(DeviceObject);

        case WMIREG_ACTION_BLOCK_IRPS:
            return WmipBlockProvider(DeviceObject);

        default:
            return STATUS_INVALID_PARAMETER;
    }
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIAllocateInstanceIds(
    _In_ GUID *Guid,
    _In_ ULONG InstanceCount,
    _Out_ ULONG *FirstInstanceId)
{
    PWMIP_INSTANCE_COUNTER Counter = NULL;
    NTSTATUS Status = STATUS_SUCCESS;
    PLIST_ENTRY Entry;
    PAGED_CODE();

    if (!WmipDataDevice)
        return STATUS_UNSUCCESSFUL;

    ExAcquireFastMutex(&InstanceCounterLock);

    for (Entry = InstanceCounterList.Flink; Entry != &InstanceCounterList; Entry = Entry->Flink)
    {
        Counter = CONTAINING_RECORD(Entry, WMIP_INSTANCE_COUNTER, ListEntry);
        if (IsEqualGUID(&Counter->Guid, Guid))
            break;

        Counter = NULL;
    }

    /* The IDs are never given back, so the counters stay forever */
    if (!Counter)
    {
        Counter = ExAllocatePoolWithTag(PagedPool, sizeof(*Counter), TAG_WMI_PROVIDER);
        if (Counter)
        {
            Counter->Guid = *Guid;
            Counter->NextId = 0;
            InsertTailList(&InstanceCounterList, &Counter->ListEntry);
        }
    }

    if (Counter)
    {
        *FirstInstanceId = Counter->NextId;
        Counter->NextId += InstanceCount;
    }
    else
    {
        Status = STATUS_INSUFFICIENT_RESOURCES;
    }

    ExReleaseFastMutex(&InstanceCounterLock);
    return Status;
}

/**
 * @brief Reads the description of a device. The caller frees the string.
 */
static
NTSTATUS
WmipReadDeviceDescription(
    _In_ PDEVICE_OBJECT PhysicalDeviceObject,
    _Out_ PUNICODE_STRING Description)
{
    ULONG Size = 0;
    NTSTATUS Status;

    Status = IoGetDeviceProperty(PhysicalDeviceObject,
                                 DevicePropertyDeviceDescription,
                                 0,
                                 NULL,
                                 &Size);
    if (Status != STATUS_BUFFER_TOO_SMALL)
        return NT_SUCCESS(Status) ? STATUS_OBJECT_NAME_NOT_FOUND : Status;

    if (Size > MAXUSHORT)
        return STATUS_NAME_TOO_LONG;

    Description->Buffer = ExAllocatePoolWithTag(PagedPool, Size, TAG_WMI_PROVIDER);
    if (!Description->Buffer)
        return STATUS_INSUFFICIENT_RESOURCES;

    Status = IoGetDeviceProperty(PhysicalDeviceObject,
                                 DevicePropertyDeviceDescription,
                                 Size,
                                 Description->Buffer,
                                 &Size);
    if (!NT_SUCCESS(Status))
    {
        ExFreePoolWithTag(Description->Buffer, TAG_WMI_PROVIDER);
        Description->Buffer = NULL;
        return Status;
    }

    Description->MaximumLength = (USHORT)Size;
    Description->Length = (USHORT)(wcsnlen(Description->Buffer, Size / sizeof(WCHAR)) *
                                   sizeof(WCHAR));
    return STATUS_SUCCESS;
}

/**
 * @brief Reads the default value of a device interface key. The caller frees the information.
 */
static
NTSTATUS
WmipReadInterfaceName(
    _In_ PUNICODE_STRING SymbolicLinkName,
    _Outptr_ PKEY_VALUE_PARTIAL_INFORMATION *Information,
    _Out_ PUNICODE_STRING Name)
{
    static UNICODE_STRING DefaultValue = { 0, 0, NULL };
    HANDLE InterfaceKey;
    ULONG Size = 0;
    NTSTATUS Status;

    *Information = NULL;

    Status = IoOpenDeviceInterfaceRegistryKey(SymbolicLinkName, KEY_READ, &InterfaceKey);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = ZwQueryValueKey(InterfaceKey,
                             &DefaultValue,
                             KeyValuePartialInformation,
                             NULL,
                             0,
                             &Size);
    if ((Status == STATUS_BUFFER_TOO_SMALL) || (Status == STATUS_BUFFER_OVERFLOW))
    {
        *Information = ExAllocatePoolWithTag(PagedPool, Size, TAG_WMI_PROVIDER);
        Status = STATUS_INSUFFICIENT_RESOURCES;
        if (*Information)
        {
            Status = ZwQueryValueKey(InterfaceKey,
                                     &DefaultValue,
                                     KeyValuePartialInformation,
                                     *Information,
                                     Size,
                                     &Size);
        }
    }

    if (NT_SUCCESS(Status))
    {
        if ((*Information)->DataLength > MAXUSHORT)
        {
            Status = STATUS_NAME_TOO_LONG;
        }
        else
        {
            Name->Buffer = (PWCH)(*Information)->Data;
            Name->MaximumLength = (USHORT)(*Information)->DataLength;
            Name->Length = (USHORT)(wcsnlen(Name->Buffer, Name->MaximumLength / sizeof(WCHAR)) *
                                    sizeof(WCHAR));
        }
    }

    if (!NT_SUCCESS(Status) && *Information)
    {
        ExFreePoolWithTag(*Information, TAG_WMI_PROVIDER);
        *Information = NULL;
    }

    ZwClose(InterfaceKey);
    return Status;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMISuggestInstanceName(
    _In_opt_ PDEVICE_OBJECT PhysicalDeviceObject,
    _In_opt_ PUNICODE_STRING SymbolicLinkName,
    _In_ BOOLEAN CombineNames,
    _Out_ PUNICODE_STRING SuggestedInstanceName)
{
    static const UNICODE_STRING Separator = RTL_CONSTANT_STRING(L"_");
    PKEY_VALUE_PARTIAL_INFORMATION Information;
    UNICODE_STRING Description = { 0 }, InterfaceName;
    NTSTATUS Status = STATUS_INVALID_PARAMETER_MIX;
    ULONG Length;
    PAGED_CODE();

    if (!WmipDataDevice)
        return STATUS_UNSUCCESSFUL;

    if (PhysicalDeviceObject)
    {
        Status = WmipReadDeviceDescription(PhysicalDeviceObject, &Description);
        if (!NT_SUCCESS(Status))
            return Status;
    }

    /* The caller frees the name, whichever one it is */
    if (!SymbolicLinkName)
    {
        *SuggestedInstanceName = Description;
        return Status;
    }

    Status = WmipReadInterfaceName(SymbolicLinkName, &Information, &InterfaceName);
    if (!NT_SUCCESS(Status))
        goto Exit;

    Length = InterfaceName.Length + sizeof(UNICODE_NULL);
    if (CombineNames)
        Length += Description.Length + Separator.Length;

    Status = STATUS_NAME_TOO_LONG;
    if (Length <= MAXUSHORT)
    {
        Status = STATUS_INSUFFICIENT_RESOURCES;
        SuggestedInstanceName->Buffer = ExAllocatePoolWithTag(PagedPool, Length, TAG_WMI_PROVIDER);
    }

    if ((Length <= MAXUSHORT) && SuggestedInstanceName->Buffer)
    {
        SuggestedInstanceName->Length = 0;
        SuggestedInstanceName->MaximumLength = (USHORT)Length;
        if (CombineNames)
        {
            RtlAppendUnicodeStringToString(SuggestedInstanceName, &Description);
            RtlAppendUnicodeStringToString(SuggestedInstanceName, &Separator);
        }
        RtlAppendUnicodeStringToString(SuggestedInstanceName, &InterfaceName);
        Status = STATUS_SUCCESS;
    }

    ExFreePoolWithTag(Information, TAG_WMI_PROVIDER);

Exit:
    if (Description.Buffer)
        ExFreePoolWithTag(Description.Buffer, TAG_WMI_PROVIDER);

    return Status;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIWriteEvent(
    _Inout_ PVOID WnodeEventItem)
{
    PWNODE_HEADER Wnode = WnodeEventItem;

    if (!WmipDataDevice)
        return STATUS_UNSUCCESSFUL;

    /* FIXME: These go to the event log, the caller keeps the buffer */
    if (Wnode->Flags & WNODE_FLAG_TRACED_GUID)
        return STATUS_SUCCESS;

    return WmipAddPendingEvent(Wnode);
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIOpenBlock(
    _In_ LPCGUID DataBlockGuid,
    _In_ ULONG DesiredAccess,
    _Out_ PVOID *DataBlockObject)
{
    HANDLE GuidObjectHandle;
    NTSTATUS Status;

    /* Events can be waited for before a provider shows up, queries need one */
    if (!(DesiredAccess & (WMIGUID_NOTIFICATION | WRITE_DAC)) &&
        !WmipIsDataBlockProvided(DataBlockGuid, WMIP_FLAGS_WITHOUT_DATA))
    {
        return STATUS_WMI_GUID_NOT_FOUND;
    }

    /* Open the GUID object */
    Status = WmipOpenGuid(DataBlockGuid,
                          DesiredAccess,
                          KernelMode,
                          &GuidObjectHandle,
                          DataBlockObject);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WmipOpenGuid failed: 0x%lx\n", Status);
        return Status;
    }

    if (DesiredAccess & WMIGUID_NOTIFICATION)
        WmipAttachListener(*DataBlockObject, TRUE);
    else if (!(DesiredAccess & WRITE_DAC))
        WmipAttachReader(*DataBlockObject);

    /* The caller only gets the reference to the object */
    ZwClose(GuidObjectHandle);

    return STATUS_SUCCESS;
}

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMIQueryAllData(
    IN PVOID DataBlockObject,
    IN OUT ULONG *InOutBufferSize,
    OUT PVOID OutBuffer)
{
    PWMIP_GUID_OBJECT GuidObject;
    NTSTATUS Status;


    Status = ObReferenceObjectByPointer(DataBlockObject,
                                        WMIGUID_QUERY,
                                        WmipGuidObjectType,
                                        KernelMode);
    if (!NT_SUCCESS(Status))
    {
        return Status;
    }

    GuidObject = DataBlockObject;
    Status = WmipQueryProviders(&GuidObject->Guid, InOutBufferSize, OutBuffer);

    ObDereferenceObject(DataBlockObject);

    return Status;
}

/**
 * @brief Allocates a request for one instance, with the instance name after the header.
 *
 * All of these requests begin like a WNODE_SINGLE_INSTANCE. DataSize is the room for the data,
 * which starts at DataOffset.
 */
static
PWNODE_SINGLE_INSTANCE
WmipAllocateInstanceRequest(
    _In_ ULONG NodeFlag,
    _In_ ULONG HeaderSize,
    _In_ PCUNICODE_STRING InstanceName,
    _In_ ULONG DataSize,
    _Out_ PULONG DataOffset)
{
    PWNODE_SINGLE_INSTANCE Request;
    PUSHORT Counted;

    *DataOffset = ALIGN_UP_BY(HeaderSize + sizeof(USHORT) + InstanceName->Length, sizeof(ULONG64));
    if (DataSize > MAXULONG - *DataOffset)
        return NULL;

    Request = ExAllocatePoolWithTag(NonPagedPool, *DataOffset + DataSize, TAG_WMI_PROVIDER);
    if (!Request)
        return NULL;

    RtlZeroMemory(Request, *DataOffset + DataSize);
    Request->WnodeHeader.BufferSize = *DataOffset + DataSize;
    Request->WnodeHeader.Flags = NodeFlag;
    Request->OffsetInstanceName = HeaderSize;

    Counted = (PUSHORT)((PUCHAR)Request + HeaderSize);
    *Counted = InstanceName->Length;
    RtlCopyMemory(Counted + 1, InstanceName->Buffer, InstanceName->Length);

    return Request;
}

/**
 * @brief Checks the access to a data block object, and sends the request to the right driver.
 */
static
NTSTATUS
WmipRequestInstance(
    _In_ PVOID DataBlockObject,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ UCHAR MinorFunction,
    _Inout_ PWNODE_SINGLE_INSTANCE Request,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnSize)
{
    PWMIP_GUID_OBJECT GuidObject = DataBlockObject;
    NTSTATUS Status;

    *ReturnSize = 0;

    Status = ObReferenceObjectByPointer(GuidObject, DesiredAccess, WmipGuidObjectType, KernelMode);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = WmipSendInstanceRequest(&GuidObject->Guid,
                                     MinorFunction,
                                     Request,
                                     BufferSize,
                                     ReturnSize);
    ObDereferenceObject(GuidObject);
    return Status;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIQuerySingleInstance(
    _In_ PVOID DataBlockObject,
    _In_ PUNICODE_STRING InstanceName,
    _Inout_ ULONG *InOutBufferSize,
    _Out_writes_bytes_opt_(*InOutBufferSize) PVOID OutBuffer)
{
    const ULONG HeaderSize = FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData);
    ULONG BufferSize = OutBuffer ? *InOutBufferSize : 0;
    ULONG DataOffset, DataSize = 0, ReturnSize;
    PWNODE_SINGLE_INSTANCE Request;
    NTSTATUS Status;

    /* The buffer has to hold the request before it gets the answer */
    if (BufferSize > HeaderSize + sizeof(USHORT) + InstanceName->Length)
        DataSize = BufferSize - HeaderSize - sizeof(USHORT) - InstanceName->Length;

    Request = WmipAllocateInstanceRequest(WNODE_FLAG_SINGLE_INSTANCE,
                                          HeaderSize,
                                          InstanceName,
                                          DataSize,
                                          &DataOffset);
    if (!Request)
        return STATUS_INSUFFICIENT_RESOURCES;

    Request->WnodeHeader.BufferSize = DataOffset;
    Request->DataBlockOffset = DataOffset;

    Status = WmipRequestInstance(DataBlockObject,
                                 WMIGUID_QUERY,
                                 IRP_MN_QUERY_SINGLE_INSTANCE,
                                 Request,
                                 max(BufferSize, DataOffset),
                                 &ReturnSize);
    if (NT_SUCCESS(Status))
    {
        if (Request->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL)
        {
            ReturnSize = ((PWNODE_TOO_SMALL)Request)->SizeNeeded;
            Status = STATUS_BUFFER_TOO_SMALL;
        }
        else if (ReturnSize > BufferSize)
        {
            Status = STATUS_BUFFER_TOO_SMALL;
        }
        else
        {
            RtlCopyMemory(OutBuffer, Request, ReturnSize);
        }

        *InOutBufferSize = ReturnSize;
    }

    ExFreePoolWithTag(Request, TAG_WMI_PROVIDER);
    return Status;
}

/**
 * @brief Runs one query for each object and links the answers.
 *
 * Queries all data without InstanceNames. Objects that have no data are left out.
 */
NTSTATUS
NTAPI
WmipQueryMultiple(
    _In_reads_(ObjectCount) PVOID *Objects,
    _In_reads_opt_(ObjectCount) PUNICODE_STRING InstanceNames,
    _In_ ULONG ObjectCount,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer)
{
    ULONG Room = Buffer ? *BufferSize : 0;
    ULONG TotalSize = 0, NodeSize, AlignedSize, i;
    PWNODE_HEADER Wnode, LastWnode = NULL;
    BOOLEAN IsShort = FALSE;
    NTSTATUS Status;

    for (i = 0; i < ObjectCount; i++)
    {
        if (!Objects[i])
            continue;

        /* Once there is no room, the others only have to tell their size */
        Wnode = NULL;
        NodeSize = 0;
        if (!IsShort && (TotalSize < Room))
        {
            Wnode = (PWNODE_HEADER)((PUCHAR)Buffer + TotalSize);
            NodeSize = Room - TotalSize;
        }

        if (InstanceNames)
            Status = IoWMIQuerySingleInstance(Objects[i], &InstanceNames[i], &NodeSize, Wnode);
        else
            Status = IoWMIQueryAllData(Objects[i], &NodeSize, Wnode);

        if (!NT_SUCCESS(Status) && (Status != STATUS_BUFFER_TOO_SMALL))
            continue;

        AlignedSize = ALIGN_UP_BY(NodeSize, sizeof(ULONG64));
        if ((AlignedSize < NodeSize) || (TotalSize + AlignedSize < TotalSize))
            return STATUS_INTEGER_OVERFLOW;

        if (!NT_SUCCESS(Status) || (AlignedSize > Room - TotalSize))
        {
            IsShort = TRUE;
            TotalSize += AlignedSize;
            continue;
        }

        RtlZeroMemory((PUCHAR)Wnode + NodeSize, AlignedSize - NodeSize);
        TotalSize += AlignedSize;

        /* An answer can be a chain itself, the next one goes to its end */
        if (LastWnode)
            LastWnode->Linkage = (ULONG)((PUCHAR)Wnode - (PUCHAR)LastWnode);
        for (LastWnode = Wnode; LastWnode->Linkage; )
            LastWnode = (PWNODE_HEADER)((PUCHAR)LastWnode + LastWnode->Linkage);
    }

    if (!TotalSize)
        return STATUS_WMI_GUID_NOT_FOUND;

    *BufferSize = TotalSize;
    return IsShort ? STATUS_BUFFER_TOO_SMALL : STATUS_SUCCESS;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIQueryAllDataMultiple(
    _In_reads_(ObjectCount) PVOID *DataBlockObjectList,
    _In_ ULONG ObjectCount,
    _Inout_ ULONG *InOutBufferSize,
    _Out_writes_bytes_opt_(*InOutBufferSize) PVOID OutBuffer)
{
    if (!DataBlockObjectList || !ObjectCount || !InOutBufferSize)
        return STATUS_INVALID_PARAMETER;

    return WmipQueryMultiple(DataBlockObjectList, NULL, ObjectCount, InOutBufferSize, OutBuffer);
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIQuerySingleInstanceMultiple(
    _In_reads_(ObjectCount) PVOID *DataBlockObjectList,
    _In_reads_(ObjectCount) PUNICODE_STRING InstanceNames,
    _In_ ULONG ObjectCount,
    _Inout_ ULONG *InOutBufferSize,
    _Out_writes_bytes_opt_(*InOutBufferSize) PVOID OutBuffer)
{
    if (!DataBlockObjectList || !InstanceNames || !ObjectCount || !InOutBufferSize)
        return STATUS_INVALID_PARAMETER;

    return WmipQueryMultiple(DataBlockObjectList,
                             InstanceNames,
                             ObjectCount,
                             InOutBufferSize,
                             OutBuffer);
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMISetSingleInstance(
    _In_ PVOID DataBlockObject,
    _In_ PUNICODE_STRING InstanceName,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer)
{
    PWNODE_SINGLE_INSTANCE Request;
    ULONG DataOffset, ReturnSize;
    NTSTATUS Status;

    Request = WmipAllocateInstanceRequest(WNODE_FLAG_SINGLE_INSTANCE,
                                          FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData),
                                          InstanceName,
                                          ValueBufferSize,
                                          &DataOffset);
    if (!Request)
        return STATUS_INSUFFICIENT_RESOURCES;

    Request->WnodeHeader.Version = Version;
    Request->DataBlockOffset = DataOffset;
    Request->SizeDataBlock = ValueBufferSize;
    RtlCopyMemory((PUCHAR)Request + DataOffset, ValueBuffer, ValueBufferSize);

    Status = WmipRequestInstance(DataBlockObject,
                                 WMIGUID_SET,
                                 IRP_MN_CHANGE_SINGLE_INSTANCE,
                                 Request,
                                 Request->WnodeHeader.BufferSize,
                                 &ReturnSize);

    ExFreePoolWithTag(Request, TAG_WMI_PROVIDER);
    return Status;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMISetSingleItem(
    _In_ PVOID DataBlockObject,
    _In_ PUNICODE_STRING InstanceName,
    _In_ ULONG DataItemId,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer)
{
    PWNODE_SINGLE_ITEM Request;
    ULONG DataOffset, ReturnSize;
    NTSTATUS Status;

    Request = (PWNODE_SINGLE_ITEM)
        WmipAllocateInstanceRequest(WNODE_FLAG_SINGLE_ITEM,
                                    FIELD_OFFSET(WNODE_SINGLE_ITEM, VariableData),
                                    InstanceName,
                                    ValueBufferSize,
                                    &DataOffset);
    if (!Request)
        return STATUS_INSUFFICIENT_RESOURCES;

    Request->WnodeHeader.Version = Version;
    Request->ItemId = DataItemId;
    Request->DataBlockOffset = DataOffset;
    Request->SizeDataItem = ValueBufferSize;
    RtlCopyMemory((PUCHAR)Request + DataOffset, ValueBuffer, ValueBufferSize);

    Status = WmipRequestInstance(DataBlockObject,
                                 WMIGUID_SET,
                                 IRP_MN_CHANGE_SINGLE_ITEM,
                                 (PWNODE_SINGLE_INSTANCE)Request,
                                 Request->WnodeHeader.BufferSize,
                                 &ReturnSize);

    ExFreePoolWithTag(Request, TAG_WMI_PROVIDER);
    return Status;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIExecuteMethod(
    _In_ PVOID DataBlockObject,
    _In_ PUNICODE_STRING InstanceName,
    _In_ ULONG MethodId,
    _In_ ULONG InBufferSize,
    _Inout_ PULONG OutBufferSize,
    _Inout_updates_bytes_to_opt_(*OutBufferSize, InBufferSize) PUCHAR InOutBuffer)
{
    ULONG DataOffset, ReturnSize, SizeNeeded;
    PWNODE_METHOD_ITEM Request;
    NTSTATUS Status;

    Request = (PWNODE_METHOD_ITEM)
        WmipAllocateInstanceRequest(WNODE_FLAG_METHOD_ITEM,
                                    FIELD_OFFSET(WNODE_METHOD_ITEM, VariableData),
                                    InstanceName,
                                    max(InBufferSize, *OutBufferSize),
                                    &DataOffset);
    if (!Request)
        return STATUS_INSUFFICIENT_RESOURCES;

    Request->MethodId = MethodId;
    Request->DataBlockOffset = DataOffset;
    Request->SizeDataBlock = InBufferSize;
    RtlCopyMemory((PUCHAR)Request + DataOffset, InOutBuffer, InBufferSize);

    Status = WmipRequestInstance(DataBlockObject,
                                 WMIGUID_EXECUTE,
                                 IRP_MN_EXECUTE_METHOD,
                                 (PWNODE_SINGLE_INSTANCE)Request,
                                 Request->WnodeHeader.BufferSize,
                                 &ReturnSize);
    if (NT_SUCCESS(Status))
    {
        SizeNeeded = Request->SizeDataBlock;
        if (Request->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL)
        {
            SizeNeeded = ((PWNODE_TOO_SMALL)Request)->SizeNeeded - DataOffset;
            Status = STATUS_BUFFER_TOO_SMALL;
        }
        else if (SizeNeeded > *OutBufferSize)
        {
            Status = STATUS_BUFFER_TOO_SMALL;
        }

        if (NT_SUCCESS(Status))
        {
            RtlCopyMemory(InOutBuffer, (PUCHAR)Request + Request->DataBlockOffset, SizeNeeded);
            *OutBufferSize = SizeNeeded;
        }
        else
        {
            *OutBufferSize = ALIGN_UP_BY(SizeNeeded, sizeof(ULONG64));
        }
    }

    ExFreePoolWithTag(Request, TAG_WMI_PROVIDER);
    return Status;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMISetNotificationCallback(
    _Inout_ PVOID Object,
    _In_ WMI_NOTIFICATION_CALLBACK Callback,
    _In_opt_ PVOID Context)
{
    WmipSetEventCallback(Object, Callback, Context);
    return STATUS_SUCCESS;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIHandleToInstanceName(
    _In_ PVOID DataBlockObject,
    _In_ HANDLE FileHandle,
    _Out_ PUNICODE_STRING InstanceName)
{
    PDEVICE_OBJECT DeviceObject;
    NTSTATUS Status;

    Status = WmipGetFileDevice(FileHandle, KernelMode, &DeviceObject);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = IoWMIDeviceObjectToInstanceName(DataBlockObject, DeviceObject, InstanceName);
    ObDereferenceObject(DeviceObject);
    return Status;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
IoWMIDeviceObjectToInstanceName(
    _In_ PVOID DataBlockObject,
    _In_ PDEVICE_OBJECT DeviceObject,
    _Out_ PUNICODE_STRING InstanceName)
{
    PWMIP_GUID_OBJECT GuidObject = DataBlockObject;
    PDEVICE_OBJECT PhysicalDeviceObject;
    PUNICODE_STRING DevicePath;
    ULONG BaseIndex, Length;
    NTSTATUS Status;

    PhysicalDeviceObject = IoGetDeviceAttachmentBaseRef(DeviceObject);
    Status = WmipFindDeviceInstance(&GuidObject->Guid,
                                    PhysicalDeviceObject,
                                    &DevicePath,
                                    &BaseIndex);
    if (NT_SUCCESS(Status))
    {
        Length = DevicePath->Length + (1 + WMIP_NAME_SUFFIX_LENGTH) * sizeof(WCHAR);
        InstanceName->Buffer = NULL;
        if (Length <= MAXUSHORT)
            InstanceName->Buffer = ExAllocatePoolWithTag(PagedPool, Length, TAG_WMI_PROVIDER);

        if (InstanceName->Buffer)
        {
            InstanceName->MaximumLength = (USHORT)Length;
            RtlStringCbPrintfW(InstanceName->Buffer, Length, L"%wZ_%lu", DevicePath, BaseIndex);
            InstanceName->Length = (USHORT)(wcslen(InstanceName->Buffer) * sizeof(WCHAR));
        }
        else
        {
            Status = STATUS_INSUFFICIENT_RESOURCES;
        }
    }

    ObDereferenceObject(PhysicalDeviceObject);
    return Status;
}

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
WmiQueryTraceInformation(IN TRACE_INFORMATION_CLASS TraceInformationClass,
                         OUT PVOID TraceInformation,
                         IN ULONG TraceInformationLength,
                         OUT PULONG RequiredLength OPTIONAL,
                         IN PVOID Buffer OPTIONAL)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @unimplemented
 */
NTSTATUS
__cdecl
WmiTraceMessage(IN TRACEHANDLE LoggerHandle,
                IN ULONG MessageFlags,
                IN LPGUID MessageGuid,
                IN USHORT MessageNumber,
                IN ...)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
WmiTraceMessageVa(IN TRACEHANDLE LoggerHandle,
                  IN ULONG MessageFlags,
                  IN LPGUID MessageGuid,
                  IN USHORT MessageNumber,
                  IN va_list MessageArgList)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
WmiFlushTrace(
    _Inout_ PWMI_TRACE_SESSION_INFO SessionInfo)
{
    return WmipControlSession(IOCTL_WMI_FLUSH_TRACE, SessionInfo);
}

LONG64
FASTCALL
WmiGetClock(IN WMI_CLOCK_TYPE ClockType,
            IN PVOID Context)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
WmiQueryTrace(
    _Inout_ PWMI_TRACE_SESSION_INFO SessionInfo)
{
    return WmipControlSession(IOCTL_WMI_QUERY_TRACE, SessionInfo);
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
WmiStartTrace(
    _Inout_ PWMI_TRACE_SESSION_INFO SessionInfo)
{
    return WmipControlSession(IOCTL_WMI_START_TRACE, SessionInfo);
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
WmiStopTrace(
    _Inout_ PWMI_TRACE_SESSION_INFO SessionInfo)
{
    return WmipControlSession(IOCTL_WMI_STOP_TRACE, SessionInfo);
}

NTSTATUS
FASTCALL
WmiTraceFastEvent(IN PWNODE_HEADER Wnode)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
WmiUpdateTrace(
    _Inout_ PWMI_TRACE_SESSION_INFO SessionInfo)
{
    return WmipControlSession(IOCTL_WMI_UPDATE_TRACE, SessionInfo);
}

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
NtTraceEvent(IN ULONG TraceHandle,
             IN ULONG Flags,
             IN ULONG TraceHeaderLength,
             IN struct _EVENT_TRACE_HEADER* TraceHeader)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*Eof*/

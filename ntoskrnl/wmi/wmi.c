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

#include "wmip.h"

#define NDEBUG
#include <debug.h>

typedef PVOID PWMI_LOGGER_INFORMATION; // FIXME

typedef enum _WMI_CLOCK_TYPE
{
    WMICT_DEFAULT,
    WMICT_SYSTEMTIME,
    WMICT_PERFCOUNTER,
    WMICT_PROCESS,
    WMICT_THREAD,
    WMICT_CPUCYCLE
} WMI_CLOCK_TYPE;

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

    WmipInitializeProviders();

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
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMIAllocateInstanceIds(IN GUID *Guid,
                         IN ULONG InstanceCount,
                         OUT ULONG *FirstInstanceId)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMISuggestInstanceName(IN PDEVICE_OBJECT PhysicalDeviceObject OPTIONAL,
                         IN PUNICODE_STRING SymbolicLinkName OPTIONAL,
                         IN BOOLEAN CombineNames,
                         OUT PUNICODE_STRING SuggestedInstanceName)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMIWriteEvent(_Inout_ PVOID WnodeEventItem)
{
    PWNODE_HEADER Header = WnodeEventItem;

    if(!Header)
    {
        DPRINT1("Got NULL Item!\n");
        return STATUS_INVALID_PARAMETER;
    }

    DPRINT1("IoWMIWriteEvent() called for WnodeEventItem %p (Flags = 0x%08lx), returning success\n",
            WnodeEventItem, Header->Flags);

    if (Header->Flags & WNODE_FLAG_TRACED_GUID)
    {
        // Never free WnodeEventItem in this case.
        DPRINT("IoWMIWriteEvent(): Flags has WNODE_FLAG_TRACED_GUID\n");
        return STATUS_SUCCESS;
    }

    /* Free the buffer if we are returning success */
    ExFreePool(WnodeEventItem);

    return STATUS_SUCCESS;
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
        !WmipIsDataBlockProvided(DataBlockGuid))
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

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMIQueryAllDataMultiple(IN PVOID *DataBlockObjectList,
                          IN ULONG ObjectCount,
                          IN OUT ULONG *InOutBufferSize,
                          OUT PVOID OutBuffer)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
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

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMIQuerySingleInstanceMultiple(IN PVOID *DataBlockObjectList,
                                 IN PUNICODE_STRING InstanceNames,
                                 IN ULONG ObjectCount,
                                 IN OUT ULONG *InOutBufferSize,
                                 OUT PVOID OutBuffer)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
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
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMISetNotificationCallback(IN PVOID Object,
                             IN WMI_NOTIFICATION_CALLBACK Callback,
                             IN PVOID Context)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMIHandleToInstanceName(IN PVOID DataBlockObject,
                          IN HANDLE FileHandle,
                          OUT PUNICODE_STRING InstanceName)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

/*
 * @unimplemented
 */
NTSTATUS
NTAPI
IoWMIDeviceObjectToInstanceName(IN PVOID DataBlockObject,
                                IN PDEVICE_OBJECT DeviceObject,
                                OUT PUNICODE_STRING InstanceName)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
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

NTSTATUS
NTAPI
WmiFlushTrace(IN OUT PWMI_LOGGER_INFORMATION LoggerInfo)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

LONG64
FASTCALL
WmiGetClock(IN WMI_CLOCK_TYPE ClockType,
            IN PVOID Context)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS
NTAPI
WmiQueryTrace(IN OUT PWMI_LOGGER_INFORMATION LoggerInfo)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS
NTAPI
WmiStartTrace(IN OUT PWMI_LOGGER_INFORMATION LoggerInfo)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS
NTAPI
WmiStopTrace(IN PWMI_LOGGER_INFORMATION LoggerInfo)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS
FASTCALL
WmiTraceFastEvent(IN PWNODE_HEADER Wnode)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS
NTAPI
WmiUpdateTrace(IN OUT PWMI_LOGGER_INFORMATION LoggerInfo)
{
    UNIMPLEMENTED;
    return STATUS_NOT_IMPLEMENTED;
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

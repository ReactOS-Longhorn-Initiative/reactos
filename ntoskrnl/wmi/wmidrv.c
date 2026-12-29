/*
 * PROJECT:         ReactOS Kernel
 * LICENSE:         GPL - See COPYING in the top level directory
 * FILE:            ntoskrnl/wmi/wmidrv.c
 * PURPOSE:         I/O Windows Management Instrumentation (WMI) Support
 * PROGRAMMERS:     Timo Kreuzer (timo.kreuzer@reactos.org)
 */

/* INCLUDES *****************************************************************/

#include <ntoskrnl.h>
#include <wmistr.h>
#include <wmiioctl.h>
#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

// FIXME: this should go to a shared header
typedef struct _WMI_UNREGISTER_GUID
{
    GUID Guid;
    ULONG Unknown10;
    ULONG Unknown14;
    ULONG Unknown18;
    ULONG Unknown1C;
} WMI_UNREGISTER_GUID, *PWMI_UNREGISTER_GUID;

typedef struct _WMI_SET_MARK
{
    ULONG Flags;
    WCHAR Mark[1];
} WMI_SET_MARK, *PWMI_SET_MARK;

PDEVICE_OBJECT WmipDataDevice;
PDEVICE_OBJECT WmipAdminDevice;


/* FUNCTIONS *****************************************************************/

DRIVER_DISPATCH WmipOpenCloseDispatch;
DRIVER_DISPATCH WmipDeviceControlDispatch;
DRIVER_DISPATCH WmipSystemControlDispatch;
DRIVER_DISPATCH WmipShutdownDispatch;

NTSTATUS
NTAPI
WmipOpenCloseDispatch(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PAGED_CODE();

    /* No work to do, just return success */
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

static
NTSTATUS
WmipCaptureGuidObjectAttributes(
    _In_ POBJECT_ATTRIBUTES GuidObjectAttributes,
    _Out_ POBJECT_ATTRIBUTES CapuredObjectAttributes,
    _Out_ PUNICODE_STRING CapturedObjectName,
    _Out_ PWSTR ObjectNameBuffer,
    _In_ KPROCESSOR_MODE AccessMode)
{
    ASSERT(AccessMode != KernelMode);

    _SEH2_TRY
    {
        /* Probe and copy the object attributes structure */
        ProbeForRead(GuidObjectAttributes,
                     sizeof(OBJECT_ATTRIBUTES),
                     sizeof(PVOID));
        *CapuredObjectAttributes = *GuidObjectAttributes;

        if (!CapuredObjectAttributes->ObjectName)
        {
            _SEH2_YIELD(return STATUS_INVALID_PARAMETER);
        }

        /* Probe and copy the object name UNICODE_STRING */
        ProbeForRead(CapuredObjectAttributes->ObjectName,
                     sizeof(UNICODE_STRING),
                     sizeof(PVOID));
        *CapturedObjectName = *CapuredObjectAttributes->ObjectName;

        /* GUID objects take no caller security, and the name must have the expected length */
        if (CapuredObjectAttributes->SecurityDescriptor ||
            CapuredObjectAttributes->SecurityQualityOfService ||
            (CapturedObjectName->Length != WMI_GUID_OBJECT_NAME_LENGTH * sizeof(WCHAR)))
        {
            _SEH2_YIELD(return STATUS_INVALID_PARAMETER);
        }

        /* Probe and copy the object name buffer */
        ProbeForRead(CapturedObjectName->Buffer,
                     CapturedObjectName->Length,
                     sizeof(WCHAR));
        RtlCopyMemory(ObjectNameBuffer,
                      CapturedObjectName->Buffer,
                      CapturedObjectName->Length);
        ObjectNameBuffer[WMI_GUID_OBJECT_NAME_LENGTH] = UNICODE_NULL;

        /* Fix pointers */
        CapturedObjectName->Buffer = ObjectNameBuffer;
        CapuredObjectAttributes->ObjectName = CapturedObjectName;
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        DPRINT1("Got exception!\n");
        _SEH2_YIELD(return _SEH2_GetExceptionCode());
    }
    _SEH2_END;

    return STATUS_SUCCESS;
}

static
NTSTATUS
WmipAddProvider(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    PWMI_ADD_PROVIDER_REQUEST RegisterGuids = Buffer;
    PWMI_ADD_PROVIDER_RESULT Result = Buffer;
    OBJECT_ATTRIBUTES LocalObjectAttributes;
    UNICODE_STRING LocalObjectName;
    WCHAR LocalObjectNameBuffer[WMI_GUID_OBJECT_NAME_LENGTH + 1];
    KPROCESSOR_MODE PreviousMode;
    HANDLE GuidObjectHandle;
    PWMIP_GUID_OBJECT GuidObject;
    TRACEHANDLE TraceHandle;
    NTSTATUS Status;

    /* Make sure the input buffer is large enough */
    if ((InputLength < sizeof(*RegisterGuids)) ||
        (*OutputLength < sizeof(*Result)) ||
        (RegisterGuids->RegInfo.BufferSize >
         (InputLength - FIELD_OFFSET(WMI_ADD_PROVIDER_REQUEST, RegInfo))))
    {
        return STATUS_UNSUCCESSFUL;
    }

    /* Make sure we have a resonable GUID count */
    if ((RegisterGuids->RegInfo.GuidCount == 0) ||
        (RegisterGuids->RegInfo.GuidCount > 0x10000))
    {
        return STATUS_UNSUCCESSFUL;
    }

    /* Capture object attributes */
    PreviousMode = ExGetPreviousMode();
    Status = WmipCaptureGuidObjectAttributes(RegisterGuids->ObjectAttributes,
                                             &LocalObjectAttributes,
                                             &LocalObjectName,
                                             LocalObjectNameBuffer,
                                             PreviousMode);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WmipCaptureGuidObjectAttributes failed: 0x%lx\n", Status);
        return Status;
    }

    /* Open a new GUID object */
    Status = WmipOpenGuidByName(&LocalObjectAttributes,
                                TRACELOG_REGISTER_GUIDS,
                                PreviousMode,
                                &GuidObjectHandle,
                                (PVOID*)&GuidObject);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WmipOpenGuidByName failed: 0x%lx\n", Status);
        return Status;
    }

    /* Return the handle, closing it removes the provider */
    TraceHandle = WmipAttachTraceProvider(GuidObject, RegisterGuids->Cookie);
    ObDereferenceObject(GuidObject);

    RtlZeroMemory(Result, sizeof(*Result));
    Result->Handle = GuidObjectHandle;
    Result->TraceHandle = TraceHandle;
    *OutputLength = sizeof(*Result);

    return STATUS_SUCCESS;
}


static
NTSTATUS
WmipRemoveProvider(
    _In_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    /* For now we have nothing to do */
    return STATUS_SUCCESS;
}

/**
 * @brief Handles the three IOCTLs that open a data block, for queries or for events.
 */
static
NTSTATUS
WmipOpenDataBlock(
    _In_ ULONG IoControlCode,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _In_ ULONG OutputLength)
{
    PWMI_OPEN_DATA_BLOCK_REQUEST OpenBlock = Buffer;
    OBJECT_ATTRIBUTES LocalObjectAttributes;
    UNICODE_STRING LocalObjectName;
    WCHAR LocalObjectNameBuffer[WMI_GUID_OBJECT_NAME_LENGTH + 1];
    KPROCESSOR_MODE PreviousMode;
    HANDLE GuidObjectHandle;
    ACCESS_MASK DesiredAccess;
    PVOID GuidObject;
    NTSTATUS Status;
    GUID Guid;

    if ((InputLength != sizeof(*OpenBlock)) || (OutputLength != sizeof(*OpenBlock)))
        return STATUS_UNSUCCESSFUL;

    /* Capture object attributes */
    PreviousMode = ExGetPreviousMode();
    Status = WmipCaptureGuidObjectAttributes(OpenBlock->ObjectAttributes,
                                             &LocalObjectAttributes,
                                             &LocalObjectName,
                                             LocalObjectNameBuffer,
                                             PreviousMode);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WmipCaptureGuidObjectAttributes failed: 0x%lx\n", Status);
        return Status;
    }

    if (LocalObjectAttributes.RootDirectory || LocalObjectAttributes.Attributes)
        return STATUS_INVALID_PARAMETER;

    Status = WmipGuidFromObjectName(&LocalObjectName, &Guid);
    if (!NT_SUCCESS(Status))
        return Status;

    /* Events can be waited for before a provider shows up, queries need one */
    if ((IoControlCode == IOCTL_WMI_OPEN_DATA_BLOCK_FOR_QUERY) &&
        !WmipIsDataBlockProvided(&Guid, WMIP_FLAGS_WITHOUT_DATA))
    {
        return STATUS_WMI_GUID_NOT_FOUND;
    }

    /* The buffers of a session can hold the events of anybody */
    DesiredAccess = OpenBlock->DesiredAccess;
    if ((IoControlCode == IOCTL_WMI_OPEN_DATA_BLOCK_FOR_EVENTS) && WmipIsSessionGuid(&Guid))
        DesiredAccess |= TRACELOG_ACCESS_REALTIME;

    Status = WmipOpenGuid(&Guid,
                          DesiredAccess,
                          PreviousMode,
                          &GuidObjectHandle,
                          &GuidObject);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WmipOpenGuid failed: 0x%lx\n", Status);
        return Status;
    }

    if (IoControlCode == IOCTL_WMI_OPEN_DATA_BLOCK_FOR_EVENTS)
        WmipAttachListener(GuidObject, FALSE);
    else if (IoControlCode == IOCTL_WMI_OPEN_DATA_BLOCK_FOR_QUERY)
        WmipAttachReader(GuidObject);

    ObDereferenceObject(GuidObject);

    /* Return the handle (user mode will close it) */
    OpenBlock->Handle64 = 0;
    OpenBlock->Handle = GuidObjectHandle;

    return STATUS_SUCCESS;
}

/**
 * @brief Handles IOCTL_WMI_READ_DATA_BLOCK. The input is a WNODE_HEADER with the block handle.
 *
 * An output buffer smaller than WMIP_MIN_ALL_DATA_SIZE fails with STATUS_BUFFER_TOO_SMALL.
 * One that holds at least that much but not all the data gets a WNODE_TOO_SMALL with the needed size.
 */
static
NTSTATUS
WmipReadDataBlock(
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    PWNODE_HEADER Wnode = Buffer;
    PWNODE_TOO_SMALL TooSmall = Buffer;
    PVOID GuidObject;
    ULONG Size;
    NTSTATUS Status;

    if (*OutputLength < WMIP_MIN_ALL_DATA_SIZE)
        return STATUS_BUFFER_TOO_SMALL;

    if ((InputLength < sizeof(*Wnode)) ||
        (Wnode->BufferSize != InputLength) ||
        !(Wnode->Flags & WNODE_FLAG_ALL_DATA) ||
        (Wnode->Flags & ~(WNODE_FLAG_ALL_DATA | WNODE_FLAG_STATIC_INSTANCE_NAMES)))
    {
        return STATUS_UNSUCCESSFUL;
    }

    Status = ObReferenceObjectByHandle(Wnode->KernelHandle,
                                       WMIGUID_QUERY,
                                       WmipGuidObjectType,
                                       ExGetPreviousMode(),
                                       &GuidObject,
                                       NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    Size = *OutputLength;
    Status = IoWMIQueryAllData(GuidObject, &Size, Buffer);
    if (Status == STATUS_BUFFER_TOO_SMALL)
    {
        RtlZeroMemory(TooSmall, sizeof(*TooSmall));
        TooSmall->WnodeHeader.BufferSize = sizeof(*TooSmall);
        TooSmall->WnodeHeader.Flags = WNODE_FLAG_TOO_SMALL;
        TooSmall->SizeNeeded = Size;
        Size = sizeof(*TooSmall);
        Status = STATUS_SUCCESS;
    }

    ObDereferenceObject(GuidObject);

    if (NT_SUCCESS(Status))
        *OutputLength = Size;

    return Status;
}

/**
 * @brief Checks the offsets and flags in a request for a single instance, item or method.
 */
static
BOOLEAN
WmipIsInstanceRequestValid(
    _In_ ULONG IoControlCode,
    _In_reads_bytes_(InputLength) PWNODE_SINGLE_INSTANCE Instance,
    _In_ ULONG InputLength,
    _In_ ULONG OutputLength)
{
    BOOLEAN HasInputData = (IoControlCode != IOCTL_WMI_READ_INSTANCE);
    BOOLEAN HasOutput = !HasInputData || (IoControlCode == IOCTL_WMI_RUN_METHOD);
    PWNODE_SINGLE_ITEM Item = (PWNODE_SINGLE_ITEM)Instance;
    ULONG NodeFlag, HeaderSize, NameOffset, DataOffset, DataSize, NameEnd;

    if ((IoControlCode == IOCTL_WMI_WRITE_ITEM) || (IoControlCode == IOCTL_WMI_RUN_METHOD))
    {
        NodeFlag = WNODE_FLAG_SINGLE_ITEM;
        if (IoControlCode == IOCTL_WMI_RUN_METHOD)
            NodeFlag = WNODE_FLAG_METHOD_ITEM;

        /* A WNODE_METHOD_ITEM has the same layout */
        HeaderSize = FIELD_OFFSET(WNODE_SINGLE_ITEM, VariableData);
        if (InputLength < HeaderSize)
            return FALSE;

        DataOffset = Item->DataBlockOffset;
        DataSize = Item->SizeDataItem;
    }
    else
    {
        NodeFlag = WNODE_FLAG_SINGLE_INSTANCE;
        HeaderSize = FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData);
        if (InputLength < HeaderSize)
            return FALSE;

        DataOffset = Instance->DataBlockOffset;
        DataSize = Instance->SizeDataBlock;
    }

    if ((Instance->WnodeHeader.BufferSize != InputLength) ||
        ((Instance->WnodeHeader.Flags & ~WNODE_FLAG_STATIC_INSTANCE_NAMES) != NodeFlag))
    {
        return FALSE;
    }

    NameEnd = HeaderSize;
    NameOffset = Instance->OffsetInstanceName;
    if (NameOffset)
    {
        if ((NameOffset < HeaderSize) ||
            (NameOffset % sizeof(WCHAR)) ||
            (NameOffset > InputLength - sizeof(USHORT)))
        {
            return FALSE;
        }

        NameEnd = NameOffset + sizeof(USHORT) + *(PUSHORT)((PUCHAR)Instance + NameOffset);
        if ((NameEnd > InputLength) || (HasOutput && (NameEnd > OutputLength)))
            return FALSE;
    }

    if (DataOffset && ((DataOffset < NameEnd) || (DataOffset % sizeof(ULONG64))))
        return FALSE;

    if (HasInputData &&
        DataOffset &&
        ((DataSize > InputLength) || (DataOffset > InputLength - DataSize)))
    {
        return FALSE;
    }

    /* The answer goes to the same place */
    return !HasOutput ||
           ((OutputLength >= HeaderSize) && DataOffset && (DataOffset <= OutputLength));
}

/**
 * @brief Handles the four IOCTLs that work on one instance of a data block.
 */
static
NTSTATUS
WmipHandleInstanceRequest(
    _In_ ULONG IoControlCode,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    PWNODE_SINGLE_INSTANCE Instance = Buffer;
    PWMIP_GUID_OBJECT GuidObject;
    ACCESS_MASK DesiredAccess;
    ULONG BufferSize, ReturnSize;
    UCHAR MinorFunction;
    NTSTATUS Status;

    if (!WmipIsInstanceRequestValid(IoControlCode, Instance, InputLength, *OutputLength))
        return STATUS_UNSUCCESSFUL;

    BufferSize = InputLength;
    switch (IoControlCode)
    {
        case IOCTL_WMI_READ_INSTANCE:
            MinorFunction = IRP_MN_QUERY_SINGLE_INSTANCE;
            DesiredAccess = WMIGUID_QUERY;
            BufferSize = *OutputLength;
            break;

        case IOCTL_WMI_WRITE_INSTANCE:
            MinorFunction = IRP_MN_CHANGE_SINGLE_INSTANCE;
            DesiredAccess = WMIGUID_SET;
            break;

        case IOCTL_WMI_WRITE_ITEM:
            MinorFunction = IRP_MN_CHANGE_SINGLE_ITEM;
            DesiredAccess = WMIGUID_SET;
            break;

        default:
            MinorFunction = IRP_MN_EXECUTE_METHOD;
            DesiredAccess = WMIGUID_EXECUTE;
            BufferSize = *OutputLength;
            break;
    }

    Status = ObReferenceObjectByHandle(Instance->WnodeHeader.KernelHandle,
                                       DesiredAccess,
                                       WmipGuidObjectType,
                                       ExGetPreviousMode(),
                                       (PVOID*)&GuidObject,
                                       NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    /* Drivers may leave gaps in the answer, so don't let old pool contents show up there */
    if (BufferSize > InputLength)
        RtlZeroMemory((PUCHAR)Buffer + InputLength, BufferSize - InputLength);

    Status = WmipSendInstanceRequest(&GuidObject->Guid,
                                     MinorFunction,
                                     Buffer,
                                     BufferSize,
                                     &ReturnSize);
    ObDereferenceObject(GuidObject);

    /* Changes have no answer */
    if (DesiredAccess == WMIGUID_SET)
        ReturnSize = 0;

    *OutputLength = ReturnSize;
    return Status;
}

/**
 * @brief Copies an instance name from user mode, the caller frees it.
 */
static
NTSTATUS
WmipCaptureInstanceName(
    _In_ const VOID *Buffer,
    _In_ USHORT Length,
    _Out_ PUNICODE_STRING Name)
{
    NTSTATUS Status = STATUS_SUCCESS;

    RtlZeroMemory(Name, sizeof(*Name));
    if (Length % sizeof(WCHAR))
        return STATUS_INVALID_PARAMETER;
    if (!Length)
        return STATUS_SUCCESS;

    Name->Buffer = ExAllocatePoolWithTag(PagedPool, Length, TAG_WMI_PROVIDER);
    if (!Name->Buffer)
        return STATUS_INSUFFICIENT_RESOURCES;

    _SEH2_TRY
    {
        if (ExGetPreviousMode() != KernelMode)
            ProbeForRead(Buffer, Length, sizeof(WCHAR));
        RtlCopyMemory(Name->Buffer, Buffer, Length);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    if (!NT_SUCCESS(Status))
    {
        ExFreePoolWithTag(Name->Buffer, TAG_WMI_PROVIDER);
        Name->Buffer = NULL;
        return Status;
    }

    Name->Length = Name->MaximumLength = Length;
    return STATUS_SUCCESS;
}

/**
 * @brief Runs several queries at once, for whole data blocks or for single instances.
 *
 * Bad handles only take their own query out of the answer.
 */
static
NTSTATUS
WmipReadMultiple(
    _In_ ULONG IoControlCode,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    PWMI_READ_INSTANCES_REQUEST Instances = Buffer;
    PWMI_DATA_BLOCK_LIST Blocks = Buffer;
    PWNODE_TOO_SMALL TooSmall = Buffer;
    PUNICODE_STRING Names = NULL;
    PVOID *Objects;
    NTSTATUS Status;
    ULONG Count, Size, i;
    HANDLE Handle;

    if ((InputLength < sizeof(Count)) || (*OutputLength < sizeof(*TooSmall)))
        return STATUS_INVALID_PARAMETER;

    /* Both requests begin with the count */
    Count = Blocks->HandleCount;
    if (!Count || (Count > WMIP_MAX_MULTIPLE_QUERIES))
        return STATUS_INVALID_PARAMETER;

    if (IoControlCode == IOCTL_WMI_READ_INSTANCES)
        Size = FIELD_OFFSET(WMI_READ_INSTANCES_REQUEST, Instances[Count]);
    else
        Size = FIELD_OFFSET(WMI_DATA_BLOCK_LIST, Blocks[Count]);
    if (InputLength < Size)
        return STATUS_INVALID_PARAMETER;

    /* The answer overwrites the request */
    Objects = ExAllocatePoolWithTag(PagedPool, Count * sizeof(*Objects), TAG_WMI_PROVIDER);
    if (!Objects)
        return STATUS_INSUFFICIENT_RESOURCES;
    RtlZeroMemory(Objects, Count * sizeof(*Objects));

    if (IoControlCode == IOCTL_WMI_READ_INSTANCES)
    {
        Names = ExAllocatePoolWithTag(PagedPool, Count * sizeof(*Names), TAG_WMI_PROVIDER);
        if (!Names)
        {
            Status = STATUS_INSUFFICIENT_RESOURCES;
            goto Exit;
        }
        RtlZeroMemory(Names, Count * sizeof(*Names));
    }

    for (i = 0; i < Count; i++)
    {
        Handle = Names ? Instances->Instances[i].Block : Blocks->Blocks[i].Handle;
        Status = ObReferenceObjectByHandle(Handle,
                                           WMIGUID_QUERY,
                                           WmipGuidObjectType,
                                           ExGetPreviousMode(),
                                           &Objects[i],
                                           NULL);
        if (!NT_SUCCESS(Status))
            Objects[i] = NULL;

        if (!Names)
            continue;

        Status = WmipCaptureInstanceName(Instances->Instances[i].Name,
                                         Instances->Instances[i].NameLength,
                                         &Names[i]);
        if (!NT_SUCCESS(Status))
            goto Exit;
    }

    Size = *OutputLength;
    Status = WmipQueryMultiple(Objects, Names, Count, &Size, Buffer);
    if (Status == STATUS_BUFFER_TOO_SMALL)
    {
        RtlZeroMemory(TooSmall, sizeof(*TooSmall));
        TooSmall->WnodeHeader.BufferSize = sizeof(*TooSmall);
        TooSmall->WnodeHeader.Flags = WNODE_FLAG_TOO_SMALL;
        TooSmall->SizeNeeded = Size;
        Size = sizeof(*TooSmall);
        Status = STATUS_SUCCESS;
    }

    *OutputLength = Size;

Exit:
    for (i = 0; i < Count; i++)
    {
        if (Objects[i])
            ObDereferenceObject(Objects[i]);
        if (Names && Names[i].Buffer)
            ExFreePoolWithTag(Names[i].Buffer, TAG_WMI_PROVIDER);
    }

    if (Names)
        ExFreePoolWithTag(Names, TAG_WMI_PROVIDER);
    ExFreePoolWithTag(Objects, TAG_WMI_PROVIDER);
    return Status;
}

/**
 * @brief Finds the instance names that belong to the device behind an open file.
 */
static
NTSTATUS
WmipTranslateFile(
    _Inout_ PWMI_FILE_INSTANCE_NAME Request,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    ULONG SizeNeeded, BaseIndex;
    PWMIP_GUID_OBJECT GuidObject;
    PDEVICE_OBJECT DeviceObject;
    PUNICODE_STRING DevicePath;
    NTSTATUS Status;

    if (InputLength != RTL_SIZEOF_THROUGH_FIELD(WMI_FILE_INSTANCE_NAME, NameLength))
        return STATUS_UNSUCCESSFUL;

    Status = WmipGetFileDevice(Request->File, ExGetPreviousMode(), &DeviceObject);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = ObReferenceObjectByHandle(Request->Block,
                                       WMIGUID_QUERY,
                                       WmipGuidObjectType,
                                       ExGetPreviousMode(),
                                       (PVOID*)&GuidObject,
                                       NULL);
    if (!NT_SUCCESS(Status))
        goto Exit;

    Status = WmipFindDeviceInstance(&GuidObject->Guid, DeviceObject, &DevicePath, &BaseIndex);
    ObDereferenceObject(GuidObject);
    if (!NT_SUCCESS(Status))
        goto Exit;

    /* Two terminators follow the name */
    SizeNeeded = FIELD_OFFSET(WMI_FILE_INSTANCE_NAME, Name) +
                 DevicePath->Length + 2 * sizeof(UNICODE_NULL);
    if (*OutputLength >= SizeNeeded)
    {
        Request->BaseIndex = BaseIndex;
        Request->NameLength = DevicePath->Length + 2 * sizeof(UNICODE_NULL);
        RtlCopyMemory(Request->Name, DevicePath->Buffer, DevicePath->Length);
        RtlZeroMemory((PUCHAR)Request->Name + DevicePath->Length, 2 * sizeof(UNICODE_NULL));
        *OutputLength = SizeNeeded;
    }
    else if (*OutputLength >= sizeof(Request->SizeNeeded))
    {
        Request->SizeNeeded = SizeNeeded;
        *OutputLength = sizeof(Request->SizeNeeded);
    }
    else
    {
        Status = STATUS_UNSUCCESSFUL;
    }

Exit:
    ObDereferenceObject(DeviceObject);
    return Status;
}

/**
 * @brief Handles IOCTL_WMI_LIST_DATA_BLOCKS. A short buffer gets as many GUIDs as fit.
 */
static
NTSTATUS
WmipListDataBlocks(
    _Out_ PWMI_GUID_LIST List,
    _Inout_ PULONG OutputLength)
{
    ULONG MaximumCount;

    if (*OutputLength < FIELD_OFFSET(WMI_GUID_LIST, Entries))
        return STATUS_BUFFER_TOO_SMALL;

    RtlZeroMemory(List, *OutputLength);
    MaximumCount = (*OutputLength - FIELD_OFFSET(WMI_GUID_LIST, Entries)) / sizeof(*List->Entries);
    WmipListProvidedGuids(List, MaximumCount);
    WmipListOpenGuids(List, MaximumCount);
    WmipListTraceProviders(List, MaximumCount);

    *OutputLength = FIELD_OFFSET(WMI_GUID_LIST, Entries) +
                    List->ReturnedCount * sizeof(*List->Entries);
    return STATUS_SUCCESS;
}

static
NTSTATUS
WmipDescribeDataBlock(
    _Inout_ PWMI_DESCRIBE_DATA_BLOCK Request,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    PWMIP_GUID_OBJECT GuidObject;
    NTSTATUS Status;

    if (*OutputLength < sizeof(*Request))
        return STATUS_BUFFER_TOO_SMALL;
    if (InputLength < RTL_SIZEOF_THROUGH_FIELD(WMI_DESCRIBE_DATA_BLOCK, Block))
        return STATUS_INVALID_HANDLE;

    Status = ObReferenceObjectByHandle(Request->Block,
                                       WMIGUID_QUERY,
                                       WmipGuidObjectType,
                                       ExGetPreviousMode(),
                                       (PVOID*)&GuidObject,
                                       NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    /* Objects that were opened for neither queries nor events don't belong to a data block */
    if (GuidObject->ListenerLink.Flink)
    {
        RtlZeroMemory(&Request->IsExpensive,
                      sizeof(*Request) - FIELD_OFFSET(WMI_DESCRIBE_DATA_BLOCK, IsExpensive));
        Request->IsExpensive = WmipIsDataBlockExpensive(&GuidObject->Guid);
        *OutputLength = sizeof(*Request);
    }
    else
    {
        Status = STATUS_WMI_GUID_DISCONNECTED;
    }

    ObDereferenceObject(GuidObject);
    return Status;
}

static
NTSTATUS
WmiSetMark(
    PWMI_SET_MARK Buffer,
    ULONG Length)
{
    UNIMPLEMENTED;
    return STATUS_SUCCESS;
}

NTSTATUS
NTAPI
WmipDeviceControlDispatch(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PIO_STACK_LOCATION IoStackLocation;
    ULONG IoControlCode;
    PVOID Buffer;
    ULONG InputLength, OutputLength;
    NTSTATUS Status;
    PAGED_CODE();

    /* Get the current stack location */
    IoStackLocation = IoGetCurrentIrpStackLocation(Irp);

    /* Get the io control parameters */
    IoControlCode = IoStackLocation->Parameters.DeviceIoControl.IoControlCode;
    Buffer = Irp->AssociatedIrp.SystemBuffer;
    InputLength = IoStackLocation->Parameters.DeviceIoControl.InputBufferLength;
    OutputLength = IoStackLocation->Parameters.DeviceIoControl.OutputBufferLength;

    switch (IoControlCode)
    {

        case IOCTL_WMI_ADD_PROVIDER:
        {
            Status = WmipAddProvider(DeviceObject,
                                     Buffer,
                                     InputLength,
                                     &OutputLength);
            break;
        }

        case IOCTL_WMI_REMOVE_PROVIDER:
        {
            Status = WmipRemoveProvider(Buffer,
                                        InputLength,
                                        &OutputLength);
            break;
        }

        case IOCTL_WMI_WAIT_FOR_EVENTS:
        {
            Status = WmipWaitForEvents(Irp,
                                       Buffer,
                                       InputLength,
                                       &OutputLength);
            break;
        }

        case 0x228168:
        {
            DPRINT1("IOCTL 0x228168 is unimplemented, ignoring\n");
            Status = STATUS_SUCCESS;
            break;
        }

        case IOCTL_WMI_OPEN_DATA_BLOCK:
        case IOCTL_WMI_OPEN_DATA_BLOCK_FOR_QUERY:
        case IOCTL_WMI_OPEN_DATA_BLOCK_FOR_EVENTS:
        {
            Status = WmipOpenDataBlock(IoControlCode, Buffer, InputLength, OutputLength);
            break;
        }

        case IOCTL_WMI_READ_DATA_BLOCK:
        {
            Status = WmipReadDataBlock(Buffer, InputLength, &OutputLength);
            break;
        }

        case IOCTL_WMI_READ_INSTANCE:
        case IOCTL_WMI_WRITE_INSTANCE:
        case IOCTL_WMI_WRITE_ITEM:
        case IOCTL_WMI_RUN_METHOD:
        {
            Status = WmipHandleInstanceRequest(IoControlCode, Buffer, InputLength, &OutputLength);
            break;
        }

        case IOCTL_WMI_READ_DATA_BLOCKS:
        case IOCTL_WMI_READ_INSTANCES:
        {
            Status = WmipReadMultiple(IoControlCode, Buffer, InputLength, &OutputLength);
            break;
        }

        case IOCTL_WMI_FILE_TO_INSTANCE_NAME:
        {
            Status = WmipTranslateFile(Buffer, InputLength, &OutputLength);
            break;
        }

        case IOCTL_WMI_LIST_DATA_BLOCKS:
        {
            Status = WmipListDataBlocks(Buffer, &OutputLength);
            break;
        }

        case IOCTL_WMI_DESCRIBE_DATA_BLOCK:
        {
            Status = WmipDescribeDataBlock(Buffer, InputLength, &OutputLength);
            break;
        }

        case IOCTL_WMI_LIST_MOF_RESOURCES:
        {
            Status = WmipListMofSources(Buffer, &OutputLength);
            break;
        }

        case IOCTL_WMI_START_TRACE:
        case IOCTL_WMI_STOP_TRACE:
        case IOCTL_WMI_QUERY_TRACE:
        case IOCTL_WMI_UPDATE_TRACE:
        case IOCTL_WMI_FLUSH_TRACE:
        {
            Status = WmipHandleSessionRequest(IoControlCode, Buffer, InputLength, &OutputLength);
            break;
        }

        case IOCTL_WMI_ENABLE_TRACE_PROVIDER:
        {
            Status = WmipEnableTraceProvider(Buffer, InputLength, &OutputLength);
            break;
        }

        case IOCTL_WMI_LOG_MARK:
        {
            if (InputLength < FIELD_OFFSET(WMI_SET_MARK, Mark))
            {
                Status = STATUS_UNSUCCESSFUL;
                break;
            }

            Status = WmiSetMark(Buffer, InputLength);
            break;
        }

        default:
            DPRINT1("Unsupported yet IOCTL: 0x%lx\n", IoControlCode);
            Status = STATUS_INVALID_DEVICE_REQUEST;
            break;
    }

    if (Status == STATUS_PENDING)
        return Status;

    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = NT_SUCCESS(Status) ? OutputLength : 0;

    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

NTSTATUS
NTAPI
WmipSystemControlDispatch(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PIO_STACK_LOCATION IoStack = IoGetCurrentIrpStackLocation(Irp);
    ULONG_PTR Information = 0;
    NTSTATUS Status = STATUS_INVALID_DEVICE_REQUEST;

    if (IoStack->Parameters.WMI.ProviderId == (ULONG_PTR)DeviceObject)
        Status = WmipHandleSMBiosRequest(IoStack, &Information);

    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Information;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

NTSTATUS
NTAPI
WmipShutdownDispatch(
  _Inout_  PDEVICE_OBJECT DeviceObject,
  _Inout_  PIRP Irp)
{
    WmipStopAllSessions();

    Irp->IoStatus.Status = STATUS_SUCCESS;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

_Function_class_(DRIVER_INITIALIZE)
_IRQL_requires_same_
NTSTATUS
NTAPI
WmipDriverEntry(
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PUNICODE_STRING RegistryPath)
{
    static UNICODE_STRING ServiceDeviceName = RTL_CONSTANT_STRING(L"\\Device\\WMIDataDevice");
    static UNICODE_STRING ServiceDosDeviceName = RTL_CONSTANT_STRING(L"\\DosDevices\\WMIDataDevice");
    static UNICODE_STRING AdminDeviceName = RTL_CONSTANT_STRING(L"\\Device\\WMIAdminDevice");
    static UNICODE_STRING AdminDosDeviceName = RTL_CONSTANT_STRING(L"\\DosDevices\\WMIAdminDevice");
    NTSTATUS Status;
    PAGED_CODE();

    /* Create the service device object */
    Status = IoCreateDevice(DriverObject,
                            0,
                            &ServiceDeviceName,
                            FILE_DEVICE_UNKNOWN,
                            FILE_DEVICE_SECURE_OPEN,
                            0,
                            &WmipDataDevice);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("Failed to create service device: 0x%lx\n", Status);
        return Status;
    }

    /* Create a symbolic link for the service device */
    Status = IoCreateSymbolicLink(&ServiceDosDeviceName, &ServiceDeviceName);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("IoCreateSymbolicLink() failed: 0x%lx\n", Status);
        IoDeleteDevice(WmipDataDevice);
        return Status;
    }

    /* Create the admin device object */
    Status = IoCreateDevice(DriverObject,
                            0,
                            &AdminDeviceName,
                            FILE_DEVICE_UNKNOWN,
                            FILE_DEVICE_SECURE_OPEN,
                            0,
                            &WmipAdminDevice);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("Failed to create admin device: 0x%lx\n", Status);
        IoDeleteDevice(WmipDataDevice);
        IoDeleteSymbolicLink(&ServiceDosDeviceName);
        return Status;
    }

    /* Create a symbolic link for the admin device */
    Status = IoCreateSymbolicLink(&AdminDosDeviceName, &AdminDeviceName);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("IoCreateSymbolicLink() failed: 0x%lx\n", Status);
        IoDeleteSymbolicLink(&ServiceDosDeviceName);
        IoDeleteDevice(WmipDataDevice);
        IoDeleteDevice(WmipAdminDevice);
        return Status;
    }

    /* Initialize dispatch routines */
    DriverObject->MajorFunction[IRP_MJ_CREATE] = WmipOpenCloseDispatch;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = WmipOpenCloseDispatch;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = WmipDeviceControlDispatch;
    DriverObject->MajorFunction[IRP_MJ_CLEANUP] = WmipOpenCloseDispatch;
    DriverObject->MajorFunction[IRP_MJ_SYSTEM_CONTROL] = WmipSystemControlDispatch;
    DriverObject->MajorFunction[IRP_MJ_SHUTDOWN] = WmipShutdownDispatch;

    /* Boot drivers read the SMBIOS tables, so make sure that the data block is there */
    IoWMIRegistrationControl(WmipDataDevice, WMIREG_ACTION_REGISTER);
    WmipWaitForProviders();

    /* Register a shutdown notification */
    IoRegisterShutdownNotification(WmipDataDevice);

    /* Initialization is done */
    WmipDataDevice->Flags &= ~DO_DEVICE_INITIALIZING;
    WmipAdminDevice->Flags &= ~DO_DEVICE_INITIALIZING;

    return STATUS_SUCCESS;
}



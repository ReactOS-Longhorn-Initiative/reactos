/*
 * PROJECT:     ReactOS ACPI to WMI Mapping Driver
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Data blocks, methods and events that the firmware describes
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "wmiacpi.h"

#define NDEBUG
#include <debug.h>

/* More than any known firmware needs, so that one try is enough */
#define INITIAL_MAPPING_SIZE    512

/* The most data that an event can carry */
#define MAXIMUM_EVENT_SIZE      1024

typedef struct _PENDING_EVENT
{
    PIO_WORKITEM WorkItem;
    GUID Guid;
    ULONG NotifyValue;
} PENDING_EVENT, *PPENDING_EVENT;

UNICODE_STRING DriverRegistryPath;

/**
 * @brief Gets the mapping for an index of WMILIB, if the firmware has that many.
 */
static
CODE_SEG("PAGE")
PWMI_MAPPING
GetMapping(
    _In_ PDEVICE_EXTENSION Extension,
    _In_ ULONG GuidIndex)
{
    PAGED_CODE();

    if (GuidIndex >= Extension->WmiLibContext.GuidCount)
        return NULL;

    return &Extension->Mappings[GuidIndex];
}

/**
 * @brief Builds the name of a control method, such as WQAB.
 */
static
CODE_SEG("PAGE")
ULONG
GetMethodName(
    _In_ CHAR Operation,
    _In_reads_(2) const UCHAR *ObjectId)
{
    PAGED_CODE();

    return 'W' | ((ULONG)Operation << 8) | ((ULONG)ObjectId[0] << 16) | ((ULONG)ObjectId[1] << 24);
}

/**
 * @brief Tells WMI which data blocks there are, _WDG has the list.
 */
static
CODE_SEG("PAGE")
NTSTATUS
LoadMappings(
    _Inout_ PDEVICE_EXTENSION Extension)
{
    PWMILIB_CONTEXT Context = &Extension->WmiLibContext;
    ULONG Size, LastSize, Count, i;
    ACPI_EVAL_INPUT_BUFFER Input;
    PWMI_MAPPING Mappings;
    PWMIGUIDREGINFO List;
    NTSTATUS Status;

    PAGED_CODE();

    Input.Signature = ACPI_EVAL_INPUT_BUFFER_SIGNATURE;
    Input.MethodNameAsUlong = 'GDW_';

    Size = INITIAL_MAPPING_SIZE;
    for (;;)
    {
        /* Notifications read them at DISPATCH_LEVEL */
        Mappings = ExAllocatePoolWithTag(NonPagedPool, Size, TAG_WMIACPI);
        if (!Mappings)
            return STATUS_INSUFFICIENT_RESOURCES;

        LastSize = Size;
        Status = EvaluateMethod(Extension->PhysicalDevice, &Input, sizeof(Input), Mappings, &Size);
        if (NT_SUCCESS(Status))
            break;

        ExFreePoolWithTag(Mappings, TAG_WMIACPI);
        if ((Status != STATUS_BUFFER_TOO_SMALL) || (Size <= LastSize))
            return Status;
    }

    Count = Size / sizeof(*Mappings);
    List = ExAllocatePoolWithTag(PagedPool, max(Count, 1) * sizeof(*List), TAG_WMIACPI);
    if (!List)
    {
        ExFreePoolWithTag(Mappings, TAG_WMIACPI);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    for (i = 0; i < Count; i++)
    {
        List[i].Guid = &Mappings[i].Guid;
        List[i].InstanceCount = Mappings[i].InstanceCount;
        List[i].Flags = 0;
        if (Mappings[i].Flags & MAPPING_FLAG_EXPENSIVE)
            List[i].Flags |= WMIREG_FLAG_EXPENSIVE;
        if (Mappings[i].Flags & MAPPING_FLAG_EVENT)
            List[i].Flags |= WMIREG_FLAG_EVENT_ONLY_GUID;
    }

    Extension->Mappings = Mappings;
    Context->GuidList = List;
    Context->GuidCount = Count;
    return STATUS_SUCCESS;
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
QueryRegistration(
    _Inout_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PULONG RegFlags,
    _Inout_ PUNICODE_STRING InstanceName,
    _Out_opt_ PUNICODE_STRING *RegistryPath,
    _Inout_ PUNICODE_STRING MofResourceName,
    _Out_opt_ PDEVICE_OBJECT *Pdo)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;

    PAGED_CODE();
    UNREFERENCED_PARAMETER(InstanceName);

    *RegFlags = WMIREG_FLAG_INSTANCE_PDO;
    *RegistryPath = DriverRegistryPath.Buffer ? &DriverRegistryPath : NULL;
    *Pdo = Extension->PhysicalDevice;
    RtlInitUnicodeString(MofResourceName, L"MofResource");

    if (Extension->WmiLibContext.GuidList)
        return STATUS_SUCCESS;

    return LoadMappings(Extension);
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
QueryDataBlock(
    _Inout_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp,
    _In_ ULONG GuidIndex,
    _In_ ULONG InstanceIndex,
    _In_ ULONG InstanceCount,
    _Out_writes_opt_(InstanceCount) PULONG InstanceLengthArray,
    _In_ ULONG BufferAvail,
    _Out_writes_bytes_opt_(BufferAvail) PUCHAR Buffer)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    ULONG MethodName, Size, i, Used = 0;
    NTSTATUS Status = STATUS_SUCCESS;
    BOOLEAN IsFull = FALSE;
    PWMI_MAPPING Mapping;
    PUCHAR Data;

    PAGED_CODE();

    Mapping = GetMapping(Extension, GuidIndex);
    if (!Mapping || (Mapping->Flags & MAPPING_FLAG_EVENT))
    {
        Status = STATUS_WMI_GUID_NOT_FOUND;
        goto Complete;
    }

    /* Methods have no data, but clients query them to find the instances */
    if (Mapping->Flags & MAPPING_FLAG_METHODS)
    {
        if (InstanceLengthArray)
            RtlZeroMemory(InstanceLengthArray, InstanceCount * sizeof(*InstanceLengthArray));
        else
            Status = STATUS_BUFFER_TOO_SMALL;
        goto Complete;
    }

    MethodName = GetMethodName('Q', Mapping->ObjectId);
    for (i = 0; i < InstanceCount; i++)
    {
        /* Instances that don't fit still count for the size */
        Used = ALIGN_UP_BY(Used, sizeof(ULONG64));
        if (Used >= BufferAvail)
            IsFull = TRUE;
        Data = IsFull ? NULL : &Buffer[Used];
        Size = IsFull ? 0 : BufferAvail - Used;

        Status = EvaluateWithInteger(Extension->PhysicalDevice,
                                     MethodName,
                                     InstanceIndex + i,
                                     Data,
                                     &Size);
        if (NT_SUCCESS(Status) && InstanceLengthArray)
            InstanceLengthArray[i] = Size;
        else if (NT_SUCCESS(Status) || (Status == STATUS_BUFFER_TOO_SMALL))
            IsFull = TRUE;
        else
            goto Complete;

        Used += Size;
    }

    Status = IsFull ? STATUS_BUFFER_TOO_SMALL : STATUS_SUCCESS;

Complete:
    return WmiCompleteRequest(DeviceObject, Irp, Status, Used, IO_NO_INCREMENT);
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
SetDataBlock(
    _Inout_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp,
    _In_ ULONG GuidIndex,
    _In_ ULONG InstanceIndex,
    _In_ ULONG BufferSize,
    _In_reads_bytes_(BufferSize) PUCHAR Buffer)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    PWMI_MAPPING Mapping;
    NTSTATUS Status;
    ULONG Size = 0;

    PAGED_CODE();

    Mapping = GetMapping(Extension, GuidIndex);
    if (!Mapping || (Mapping->Flags & (MAPPING_FLAG_METHODS | MAPPING_FLAG_EVENT)))
    {
        Status = STATUS_WMI_GUID_NOT_FOUND;
    }
    else
    {
        Status = EvaluateWithData(Extension->PhysicalDevice,
                                  GetMethodName('S', Mapping->ObjectId),
                                  &InstanceIndex,
                                  1,
                                  !!(Mapping->Flags & MAPPING_FLAG_STRING),
                                  Buffer,
                                  BufferSize,
                                  NULL,
                                  &Size);

        /* Nobody asks for a result, so it can't be too large */
        if (Status == STATUS_BUFFER_TOO_SMALL)
            Status = STATUS_SUCCESS;
    }

    return WmiCompleteRequest(DeviceObject, Irp, Status, 0, IO_NO_INCREMENT);
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
SetDataItem(
    _Inout_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp,
    _In_ ULONG GuidIndex,
    _In_ ULONG InstanceIndex,
    _In_ ULONG DataItemId,
    _In_ ULONG BufferSize,
    _In_reads_bytes_(BufferSize) PUCHAR Buffer)
{
    PAGED_CODE();
    UNREFERENCED_PARAMETER(GuidIndex);
    UNREFERENCED_PARAMETER(InstanceIndex);
    UNREFERENCED_PARAMETER(DataItemId);
    UNREFERENCED_PARAMETER(BufferSize);
    UNREFERENCED_PARAMETER(Buffer);

    return WmiCompleteRequest(DeviceObject,
                              Irp,
                              STATUS_INVALID_DEVICE_REQUEST,
                              0,
                              IO_NO_INCREMENT);
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
ExecuteMethod(
    _Inout_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp,
    _In_ ULONG GuidIndex,
    _In_ ULONG InstanceIndex,
    _In_ ULONG MethodId,
    _In_ ULONG InBufferSize,
    _In_ ULONG OutBufferSize,
    _Inout_updates_bytes_(max(InBufferSize, OutBufferSize)) PUCHAR Buffer)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    ULONG Integers[2] = { InstanceIndex, MethodId };
    ULONG Size = OutBufferSize;
    PWMI_MAPPING Mapping;
    NTSTATUS Status;

    PAGED_CODE();

    Mapping = GetMapping(Extension, GuidIndex);
    if (!Mapping || !(Mapping->Flags & MAPPING_FLAG_METHODS))
    {
        Status = STATUS_WMI_GUID_NOT_FOUND;
        Size = 0;
    }
    else
    {
        Status = EvaluateWithData(Extension->PhysicalDevice,
                                  GetMethodName('M', Mapping->ObjectId),
                                  Integers,
                                  RTL_NUMBER_OF(Integers),
                                  !!(Mapping->Flags & MAPPING_FLAG_STRING),
                                  Buffer,
                                  InBufferSize,
                                  Buffer,
                                  &Size);

        /* The method ran, and without a buffer the caller doesn't want the result */
        if ((Status == STATUS_BUFFER_TOO_SMALL) && (OutBufferSize == 0))
        {
            Status = STATUS_SUCCESS;
            Size = 0;
        }
    }

    return WmiCompleteRequest(DeviceObject, Irp, Status, Size, IO_NO_INCREMENT);
}

/**
 * @brief Asks the firmware for the data of an event and hands both to WMI.
 */
static
CODE_SEG("PAGE")
VOID
NTAPI
EventWorker(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_opt_ PVOID Context)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    PPENDING_EVENT Event = Context;
    ULONG Size = MAXIMUM_EVENT_SIZE;
    PVOID Data;

    PAGED_CODE();

    /* WMI frees the data */
    Data = ExAllocatePoolWithTag(NonPagedPool, Size, TAG_WMIACPI);
    if (!Data ||
        !NT_SUCCESS(EvaluateWithInteger(Extension->PhysicalDevice,
                                        'DEW_',
                                        Event->NotifyValue,
                                        Data,
                                        &Size)))
    {
        Size = 0;
    }
    WmiFireEvent(DeviceObject, &Event->Guid, 0, Size, Data);

    IoReleaseRemoveLock(&Extension->RemoveLock, Event);
    IoFreeWorkItem(Event->WorkItem);
    ExFreePoolWithTag(Event, TAG_WMIACPI);
}

/**
 * @brief Starts to raise one event, control methods can't run at the IRQL of a notification.
 */
static
VOID
QueueEvent(
    _In_ PDEVICE_EXTENSION Extension,
    _In_ PWMI_MAPPING Mapping,
    _In_ ULONG NotifyValue)
{
    PPENDING_EVENT Event;

    Event = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Event), TAG_WMIACPI);
    if (!Event)
        goto FireWithoutData;

    Event->Guid = Mapping->Guid;
    Event->NotifyValue = NotifyValue;
    Event->WorkItem = IoAllocateWorkItem(Extension->Self);
    if (!Event->WorkItem)
        goto FreeEvent;

    if (!NT_SUCCESS(IoAcquireRemoveLock(&Extension->RemoveLock, Event)))
    {
        IoFreeWorkItem(Event->WorkItem);
        goto FreeEvent;
    }

    IoQueueWorkItem(Event->WorkItem, EventWorker, DelayedWorkQueue, Event);
    return;

FreeEvent:
    ExFreePoolWithTag(Event, TAG_WMIACPI);
FireWithoutData:
    WmiFireEvent(Extension->Self, &Mapping->Guid, 0, 0, NULL);
}

/**
 * @brief Called by the ACPI driver when ASL runs Notify for the device.
 */
static
VOID
NTAPI
NotifyCallback(
    _In_ PVOID Context,
    _In_ ULONG NotifyValue)
{
    PDEVICE_OBJECT DeviceObject = Context;
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    PWMI_MAPPING Mapping;
    ULONG i;

    if (!NT_SUCCESS(IoAcquireRemoveLock(&Extension->RemoveLock, DeviceObject)))
        return;

    for (i = 0; i < Extension->WmiLibContext.GuidCount; i++)
    {
        Mapping = &Extension->Mappings[i];
        if ((Mapping->Flags & MAPPING_FLAG_EVENT) && (Mapping->NotifyValue == NotifyValue))
            QueueEvent(Extension, Mapping, NotifyValue);
    }

    IoReleaseRemoveLock(&Extension->RemoveLock, DeviceObject);
}

/**
 * @brief Asks the top of the device stack for the direct call interface of ACPI.
 */
static
CODE_SEG("PAGE")
NTSTATUS
QueryAcpiInterface(
    _In_ PDEVICE_EXTENSION Extension)
{
    PIO_STACK_LOCATION IoStack;
    IO_STATUS_BLOCK IoStatus;
    PDEVICE_OBJECT TopDevice;
    NTSTATUS Status;
    KEVENT Event;
    PIRP Irp;

    PAGED_CODE();

    TopDevice = IoGetAttachedDeviceReference(Extension->PhysicalDevice);
    KeInitializeEvent(&Event, SynchronizationEvent, FALSE);
    Irp = IoBuildSynchronousFsdRequest(IRP_MJ_PNP, TopDevice, NULL, 0, NULL, &Event, &IoStatus);
    if (!Irp)
    {
        ObDereferenceObject(TopDevice);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    Irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    IoStack = IoGetNextIrpStackLocation(Irp);
    IoStack->MinorFunction = IRP_MN_QUERY_INTERFACE;
    IoStack->Parameters.QueryInterface.InterfaceType = &GUID_ACPI_INTERFACE_STANDARD;
    IoStack->Parameters.QueryInterface.Size = sizeof(Extension->AcpiInterface);
    IoStack->Parameters.QueryInterface.Version = 1;
    IoStack->Parameters.QueryInterface.Interface = (PINTERFACE)&Extension->AcpiInterface;
    IoStack->Parameters.QueryInterface.InterfaceSpecificData = NULL;

    Status = IoCallDriver(TopDevice, Irp);
    if (Status == STATUS_PENDING)
    {
        KeWaitForSingleObject(&Event, Executive, KernelMode, FALSE, NULL);
        Status = IoStatus.Status;
    }

    ObDereferenceObject(TopDevice);
    return Status;
}

/**
 * @brief Registers for notifications of the device, once for all events.
 */
static
CODE_SEG("PAGE")
NTSTATUS
StartNotifications(
    _In_ PDEVICE_EXTENSION Extension)
{
    PACPI_INTERFACE_STANDARD Interface = &Extension->AcpiInterface;
    NTSTATUS Status = STATUS_SUCCESS;

    PAGED_CODE();

    KeWaitForSingleObject(&Extension->NotifyMutex, Executive, KernelMode, FALSE, NULL);

    if (!Extension->HasInterface)
    {
        Status = QueryAcpiInterface(Extension);
        Extension->HasInterface = NT_SUCCESS(Status);
    }

    if (Extension->HasInterface && !Extension->IsNotifyRegistered)
    {
        Status = Interface->RegisterForDeviceNotifications(Interface->Context,
                                                           NotifyCallback,
                                                           Extension->Self);
        Extension->IsNotifyRegistered = NT_SUCCESS(Status);
    }

    KeReleaseMutex(&Extension->NotifyMutex, FALSE);
    return Status;
}

/**
 * @brief Ends the notifications and gives the interface back.
 */
CODE_SEG("PAGE")
VOID
NTAPI
StopNotifications(
    _In_ PDEVICE_EXTENSION Extension)
{
    PACPI_INTERFACE_STANDARD Interface = &Extension->AcpiInterface;

    PAGED_CODE();

    KeWaitForSingleObject(&Extension->NotifyMutex, Executive, KernelMode, FALSE, NULL);

    if (Extension->IsNotifyRegistered)
        Interface->UnregisterForDeviceNotifications(Interface->Context, NotifyCallback);
    Extension->IsNotifyRegistered = FALSE;

    if (Extension->HasInterface)
        Interface->InterfaceDereference(Interface->Context);
    Extension->HasInterface = FALSE;

    KeReleaseMutex(&Extension->NotifyMutex, FALSE);
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
FunctionControl(
    _Inout_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp,
    _In_ ULONG GuidIndex,
    _In_ WMIENABLEDISABLECONTROL Function,
    _In_ BOOLEAN Enable)
{
    static const CHAR HexDigits[] = "0123456789ABCDEF";
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    NTSTATUS Status = STATUS_SUCCESS;
    ULONG MethodName = 0, Size = 0;
    PWMI_MAPPING Mapping;
    UCHAR Suffix[2];

    PAGED_CODE();

    Mapping = GetMapping(Extension, GuidIndex);
    if (Mapping && (Function == WmiDataBlockControl))
    {
        MethodName = GetMethodName('C', Mapping->ObjectId);
    }
    else if (Mapping && (Mapping->Flags & MAPPING_FLAG_EVENT))
    {
        if (Enable)
            Status = StartNotifications(Extension);

        /* Here the notification value is part of the name */
        Suffix[0] = HexDigits[Mapping->NotifyValue >> 4];
        Suffix[1] = HexDigits[Mapping->NotifyValue & 0xF];
        MethodName = GetMethodName('E', Suffix);
    }

    if (MethodName && NT_SUCCESS(Status))
    {
        Status = EvaluateWithInteger(Extension->PhysicalDevice,
                                     MethodName,
                                     Enable ? 1 : 0,
                                     NULL,
                                     &Size);
        if (Status == STATUS_BUFFER_TOO_SMALL)
            Status = STATUS_SUCCESS;
    }

    return WmiCompleteRequest(DeviceObject, Irp, Status, 0, IO_NO_INCREMENT);
}

/**
 * @brief Sets the functions that WMILIB calls for a device.
 */
CODE_SEG("PAGE")
VOID
NTAPI
InitializeWmiContext(
    _Out_ PWMILIB_CONTEXT Context)
{
    PAGED_CODE();

    RtlZeroMemory(Context, sizeof(*Context));
    Context->QueryWmiRegInfo = QueryRegistration;
    Context->QueryWmiDataBlock = QueryDataBlock;
    Context->SetWmiDataBlock = SetDataBlock;
    Context->SetWmiDataItem = SetDataItem;
    Context->ExecuteWmiMethod = ExecuteMethod;
    Context->WmiFunctionControl = FunctionControl;
}

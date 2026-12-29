/*
 * PROJECT:     ReactOS ACPI to WMI Mapping Driver
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Driver entry point and dispatch routines
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "wmiacpi.h"

#define NDEBUG
#include <debug.h>

static DRIVER_ADD_DEVICE AddDevice;
static DRIVER_UNLOAD Unload;
static DRIVER_DISPATCH_PAGED DispatchPnp;
static DRIVER_DISPATCH_PAGED DispatchSystemControl;
static DRIVER_DISPATCH DispatchPower;
static DRIVER_DISPATCH DispatchForward;

DRIVER_INITIALIZE DriverEntry;

/**
 * @brief Takes the remove lock for a request, or fails it if the device is gone.
 */
static
NTSTATUS
AcquireForIrp(
    _In_ PDEVICE_EXTENSION Extension,
    _Inout_ PIRP Irp)
{
    NTSTATUS Status;

    Status = IoAcquireRemoveLock(&Extension->RemoveLock, Irp);
    if (NT_SUCCESS(Status))
        return Status;

    Irp->IoStatus.Status = STATUS_UNSUCCESSFUL;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_UNSUCCESSFUL;
}

static
NTSTATUS
NTAPI
DispatchForward(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    NTSTATUS Status;

    Status = AcquireForIrp(Extension, Irp);
    if (!NT_SUCCESS(Status))
        return Status;

    IoSkipCurrentIrpStackLocation(Irp);
    Status = IoCallDriver(Extension->LowerDevice, Irp);
    IoReleaseRemoveLock(&Extension->RemoveLock, Irp);
    return Status;
}

static
NTSTATUS
NTAPI
DispatchPower(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    NTSTATUS Status;

    Status = AcquireForIrp(Extension, Irp);
    if (!NT_SUCCESS(Status))
        return Status;

    PoStartNextPowerIrp(Irp);
    IoSkipCurrentIrpStackLocation(Irp);
    Status = PoCallDriver(Extension->LowerDevice, Irp);
    IoReleaseRemoveLock(&Extension->RemoveLock, Irp);
    return Status;
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
DispatchSystemControl(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    SYSCTL_IRP_DISPOSITION Disposition = IrpProcessed;
    NTSTATUS Status;

    PAGED_CODE();

    Status = AcquireForIrp(Extension, Irp);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = WmiSystemControl(&Extension->WmiLibContext, DeviceObject, Irp, &Disposition);
    if (Disposition == IrpNotCompleted)
    {
        IoCompleteRequest(Irp, IO_NO_INCREMENT);
    }
    else if (Disposition != IrpProcessed)
    {
        IoSkipCurrentIrpStackLocation(Irp);
        Status = IoCallDriver(Extension->LowerDevice, Irp);
    }

    IoReleaseRemoveLock(&Extension->RemoveLock, Irp);
    return Status;
}

/**
 * @brief Takes the data blocks away from WMI, this waits for requests that still run.
 */
static
CODE_SEG("PAGE")
VOID
StopDevice(
    _In_ PDEVICE_EXTENSION Extension)
{
    PAGED_CODE();

    StopNotifications(Extension);

    if (Extension->IsRegistered)
        IoWMIRegistrationControl(Extension->Self, WMIREG_ACTION_DEREGISTER);
    Extension->IsRegistered = FALSE;
}

/**
 * @brief Starts the lower drivers first, because WMI needs to run a control method.
 */
static
CODE_SEG("PAGE")
NTSTATUS
StartDevice(
    _In_ PDEVICE_EXTENSION Extension,
    _Inout_ PIRP Irp)
{
    NTSTATUS Status;

    PAGED_CODE();

    if (!IoForwardIrpSynchronously(Extension->LowerDevice, Irp))
        Irp->IoStatus.Status = STATUS_UNSUCCESSFUL;

    Status = Irp->IoStatus.Status;
    if (NT_SUCCESS(Status) && !Extension->IsRegistered)
    {
        Status = IoWMIRegistrationControl(Extension->Self, WMIREG_ACTION_REGISTER);
        if (NT_SUCCESS(Status))
            Extension->IsRegistered = TRUE;
        else
            DPRINT1("Failed to register with WMI: 0x%08lx\n", Status);
    }

    Irp->IoStatus.Status = Status;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

static
CODE_SEG("PAGE")
NTSTATUS
RemoveDevice(
    _In_ PDEVICE_EXTENSION Extension,
    _Inout_ PIRP Irp)
{
    NTSTATUS Status;

    PAGED_CODE();

    StopDevice(Extension);
    IoReleaseRemoveLockAndWait(&Extension->RemoveLock, Irp);

    /* Nobody can use the mappings anymore */
    if (Extension->WmiLibContext.GuidList)
        ExFreePoolWithTag(Extension->WmiLibContext.GuidList, TAG_WMIACPI);
    if (Extension->Mappings)
        ExFreePoolWithTag(Extension->Mappings, TAG_WMIACPI);

    IoSkipCurrentIrpStackLocation(Irp);
    Status = IoCallDriver(Extension->LowerDevice, Irp);

    IoDetachDevice(Extension->LowerDevice);
    IoDeleteDevice(Extension->Self);
    return Status;
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
DispatchPnp(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PDEVICE_EXTENSION Extension = DeviceObject->DeviceExtension;
    NTSTATUS Status;

    PAGED_CODE();

    Status = AcquireForIrp(Extension, Irp);
    if (!NT_SUCCESS(Status))
        return Status;

    switch (IoGetCurrentIrpStackLocation(Irp)->MinorFunction)
    {
        case IRP_MN_START_DEVICE:
            Status = StartDevice(Extension, Irp);
            break;

        case IRP_MN_REMOVE_DEVICE:
            return RemoveDevice(Extension, Irp);

        /* Events could get lost in the meantime */
        case IRP_MN_QUERY_STOP_DEVICE:
            Status = STATUS_UNSUCCESSFUL;
            Irp->IoStatus.Status = Status;
            IoCompleteRequest(Irp, IO_NO_INCREMENT);
            break;

        case IRP_MN_SURPRISE_REMOVAL:
            StopDevice(Extension);
            Irp->IoStatus.Information = 0;
            /* fall through */

        case IRP_MN_QUERY_REMOVE_DEVICE:
        case IRP_MN_CANCEL_REMOVE_DEVICE:
        case IRP_MN_CANCEL_STOP_DEVICE:
            Irp->IoStatus.Status = STATUS_SUCCESS;
            /* fall through */

        default:
            IoSkipCurrentIrpStackLocation(Irp);
            Status = IoCallDriver(Extension->LowerDevice, Irp);
            break;
    }

    IoReleaseRemoveLock(&Extension->RemoveLock, Irp);
    return Status;
}

static
CODE_SEG("PAGE")
NTSTATUS
NTAPI
AddDevice(
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PDEVICE_OBJECT PhysicalDeviceObject)
{
    PDEVICE_EXTENSION Extension;
    PDEVICE_OBJECT DeviceObject;
    NTSTATUS Status;

    PAGED_CODE();

    Status = IoCreateDevice(DriverObject,
                            sizeof(*Extension),
                            NULL,
                            FILE_DEVICE_UNKNOWN,
                            0,
                            FALSE,
                            &DeviceObject);
    if (!NT_SUCCESS(Status))
        return Status;

    Extension = DeviceObject->DeviceExtension;
    RtlZeroMemory(Extension, sizeof(*Extension));
    Extension->Self = DeviceObject;
    Extension->PhysicalDevice = PhysicalDeviceObject;
    KeInitializeMutex(&Extension->NotifyMutex, 0);
    IoInitializeRemoveLock(&Extension->RemoveLock, TAG_WMIACPI, 0, 0);
    InitializeWmiContext(&Extension->WmiLibContext);

    Extension->LowerDevice = IoAttachDeviceToDeviceStack(DeviceObject, PhysicalDeviceObject);
    if (!Extension->LowerDevice)
    {
        IoDeleteDevice(DeviceObject);
        return STATUS_UNSUCCESSFUL;
    }

    DeviceObject->Flags |= Extension->LowerDevice->Flags & DO_POWER_PAGABLE;
    DeviceObject->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}

static
CODE_SEG("PAGE")
VOID
NTAPI
Unload(
    _In_ PDRIVER_OBJECT DriverObject)
{
    PAGED_CODE();
    UNREFERENCED_PARAMETER(DriverObject);

    if (DriverRegistryPath.Buffer)
        ExFreePoolWithTag(DriverRegistryPath.Buffer, TAG_WMIACPI);
}

CODE_SEG("INIT")
NTSTATUS
NTAPI
DriverEntry(
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PUNICODE_STRING RegistryPath)
{
    /* WMI finds the MOF resource through the path, but the data works without it */
    DriverRegistryPath.Buffer = ExAllocatePoolWithTag(PagedPool, RegistryPath->Length, TAG_WMIACPI);
    if (DriverRegistryPath.Buffer)
    {
        DriverRegistryPath.MaximumLength = RegistryPath->Length;
        RtlCopyUnicodeString(&DriverRegistryPath, RegistryPath);
    }

    DriverObject->DriverUnload = Unload;
    DriverObject->DriverExtension->AddDevice = AddDevice;
    DriverObject->MajorFunction[IRP_MJ_CREATE] = DispatchForward;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = DispatchForward;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DispatchForward;
    DriverObject->MajorFunction[IRP_MJ_POWER] = DispatchPower;
    DriverObject->MajorFunction[IRP_MJ_PNP] = DispatchPnp;
    DriverObject->MajorFunction[IRP_MJ_SYSTEM_CONTROL] = DispatchSystemControl;
    return STATUS_SUCCESS;
}

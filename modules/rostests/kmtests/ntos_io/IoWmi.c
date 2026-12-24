/*
 * PROJECT:     ReactOS kernel-mode tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for WMI provider registration
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <kmt_test.h>
#include <wmistr.h>

typedef struct _REG_REQUEST
{
    KEVENT Event;
    PDEVICE_OBJECT DeviceObject;
    BOOLEAN RefuseEx;
    ULONG ExCount;
    ULONG Count;
    ULONG_PTR ProviderId;
    PVOID DataPath;
    ULONG BufferSize;
} REG_REQUEST, *PREG_REQUEST;

static REG_REQUEST Request;

static DRIVER_DISPATCH TestSystemControl;

static
NTSTATUS
NTAPI
TestSystemControl(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PIO_STACK_LOCATION IoStack = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS Status = Irp->IoStatus.Status;
    PWMIREGINFOW RegInfo;

    if ((DeviceObject == Request.DeviceObject) &&
        ((IoStack->MinorFunction == IRP_MN_REGINFO) ||
         (IoStack->MinorFunction == IRP_MN_REGINFO_EX)))
    {
        if (IoStack->MinorFunction == IRP_MN_REGINFO_EX)
            Request.ExCount++;

        if ((IoStack->MinorFunction == IRP_MN_REGINFO) || !Request.RefuseEx)
        {
            Request.Count++;
            Request.ProviderId = IoStack->Parameters.WMI.ProviderId;
            Request.DataPath = IoStack->Parameters.WMI.DataPath;
            Request.BufferSize = IoStack->Parameters.WMI.BufferSize;

            RegInfo = IoStack->Parameters.WMI.Buffer;
            RtlZeroMemory(RegInfo, sizeof(*RegInfo));
            RegInfo->BufferSize = sizeof(*RegInfo);
            Irp->IoStatus.Information = sizeof(*RegInfo);
            Status = STATUS_SUCCESS;
            KeSetEvent(&Request.Event, IO_NO_INCREMENT, FALSE);
        }
    }

    Irp->IoStatus.Status = Status;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

static
VOID
CheckRequest(
    _In_ ULONG_PTR DataPath,
    _In_ BOOLEAN RefuseEx)
{
    LARGE_INTEGER Timeout;
    NTSTATUS Status;

    /* The request comes from a worker thread */
    Timeout.QuadPart = -10 * 1000 * 1000 * 10;
    Status = KeWaitForSingleObject(&Request.Event, Executive, KernelMode, FALSE, &Timeout);
    ok_eq_hex(Status, STATUS_SUCCESS);

    ok_eq_ulong(Request.Count, 1UL);
    ok(Request.ExCount >= 1, "IRP_MN_REGINFO_EX was not tried first\n");
    ok_eq_pointer((PVOID)Request.ProviderId, Request.DeviceObject);
    ok_eq_pointer(Request.DataPath, (PVOID)DataPath);
    ok(Request.BufferSize >= sizeof(WMIREGINFOW), "BufferSize = %lu\n", Request.BufferSize);

    Request.Count = 0;
    Request.ExCount = 0;
    Request.RefuseEx = RefuseEx;
}

static
VOID
TestRequests(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PDRIVER_DISPATCH OldDispatch = KmtDriverObject->MajorFunction[IRP_MJ_SYSTEM_CONTROL];
    NTSTATUS Status;

    RtlZeroMemory(&Request, sizeof(Request));
    KeInitializeEvent(&Request.Event, SynchronizationEvent, FALSE);
    Request.DeviceObject = DeviceObject;
    KmtDriverObject->MajorFunction[IRP_MJ_SYSTEM_CONTROL] = TestSystemControl;

    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_REGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CheckRequest(WMIREGISTER, TRUE);

    /* This time only the older request works */
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_UPDATE_GUIDS);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CheckRequest(WMIUPDATE, FALSE);

    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_DEREGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);

    KmtDriverObject->MajorFunction[IRP_MJ_SYSTEM_CONTROL] = OldDispatch;
}

START_TEST(IoWmi)
{
    PDEVICE_OBJECT DeviceObject;
    ULONG ProviderId;
    NTSTATUS Status;

    Status = IoCreateDevice(KmtDriverObject, 0, NULL, FILE_DEVICE_UNKNOWN, 0, FALSE, &DeviceObject);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (skip(NT_SUCCESS(Status), "No device\n"))
        return;

    /* Nothing but registering works on an unknown device */
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_DEREGISTER);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_REREGISTER);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_UPDATE_GUIDS);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_BLOCK_IRPS);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
#ifdef _WIN64
    ok_eq_ulong(IoWMIDeviceObjectToProviderId(DeviceObject), 0UL);
#endif

    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_REGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ProviderId = IoWMIDeviceObjectToProviderId(DeviceObject);
    ok(ProviderId != 0, "ProviderId is 0\n");

    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_REGISTER);
    ok_eq_hex(Status, STATUS_OBJECT_NAME_EXISTS);
    ok_eq_ulong(IoWMIDeviceObjectToProviderId(DeviceObject), ProviderId);

    Status = IoWMIRegistrationControl(DeviceObject, 0);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_BLOCK_IRPS + 1);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);

    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_UPDATE_GUIDS);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_REREGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_BLOCK_IRPS);
    ok_eq_hex(Status, STATUS_SUCCESS);

    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_DEREGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_DEREGISTER);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);

    TestRequests(DeviceObject);

    IoDeleteDevice(DeviceObject);
}

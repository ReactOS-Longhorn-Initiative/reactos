/*
 * PROJECT:     ReactOS kernel-mode tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for WMI provider registration
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <kmt_test.h>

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

    IoDeleteDevice(DeviceObject);
}

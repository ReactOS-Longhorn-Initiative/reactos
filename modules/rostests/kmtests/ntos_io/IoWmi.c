/*
 * PROJECT:     ReactOS kernel-mode tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for WMI provider registration
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <kmt_test.h>
#include <wmistr.h>
#include <ntstrsafe.h>

#define TEST_INSTANCES 2

static const GUID TestGuid =
    { 0x3b0d1c52, 0x7e44, 0x4f19, { 0x9a, 0x26, 0x51, 0xc8, 0x0e, 0x7d, 0x43, 0xb2 } };
static const WCHAR TestBaseName[] = L"KmtWmi";

/* The base name follows the only GUID, and one number for each instance follows the node */
#define TEST_NAME_LENGTH (sizeof(TestBaseName) - sizeof(UNICODE_NULL))
#define TEST_NAME_OFFSET FIELD_OFFSET(WMIREGINFOW, WmiRegGuid[1])
#define TEST_REG_INFO_SIZE (ULONG)(TEST_NAME_OFFSET + sizeof(USHORT) + TEST_NAME_LENGTH)
#define TEST_NODE_SIZE (ULONG)(sizeof(WNODE_ALL_DATA) + TEST_INSTANCES * sizeof(ULONG))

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
    PWNODE_TOO_SMALL TooSmall;
    PWMIREGINFOW RegInfo;
    PWNODE_ALL_DATA Node;
    PUSHORT Name;
    PULONG Values;
    ULONG i;

    if ((DeviceObject == Request.DeviceObject) &&
        (IoStack->MinorFunction == IRP_MN_QUERY_ALL_DATA) &&
        IsEqualGUID(IoStack->Parameters.WMI.DataPath, &TestGuid))
    {
        ok_eq_pointer((PVOID)IoStack->Parameters.WMI.ProviderId, DeviceObject);

        Node = IoStack->Parameters.WMI.Buffer;
        ok(!!(Node->WnodeHeader.Flags & WNODE_FLAG_ALL_DATA), "No WNODE_FLAG_ALL_DATA\n");
        ok(!!(Node->WnodeHeader.Flags & WNODE_FLAG_STATIC_INSTANCE_NAMES),
           "No WNODE_FLAG_STATIC_INSTANCE_NAMES\n");

        if (IoStack->Parameters.WMI.BufferSize < TEST_NODE_SIZE)
        {
            TooSmall = IoStack->Parameters.WMI.Buffer;
            TooSmall->WnodeHeader.BufferSize = sizeof(*TooSmall);
            TooSmall->WnodeHeader.Flags |= WNODE_FLAG_TOO_SMALL;
            TooSmall->SizeNeeded = TEST_NODE_SIZE;
            Irp->IoStatus.Information = sizeof(*TooSmall);
        }
        else
        {
            Node->WnodeHeader.BufferSize = TEST_NODE_SIZE;
            Node->WnodeHeader.Flags |= WNODE_FLAG_FIXED_INSTANCE_SIZE;
            Node->DataBlockOffset = sizeof(*Node);
            Node->InstanceCount = TEST_INSTANCES;
            Node->FixedInstanceSize = sizeof(*Values);
            Values = (PULONG)(Node + 1);
            for (i = 0; i < TEST_INSTANCES; i++)
                Values[i] = 0x1000 + i;
            Irp->IoStatus.Information = TEST_NODE_SIZE;
        }

        Status = STATUS_SUCCESS;
    }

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
            RtlZeroMemory(RegInfo, TEST_REG_INFO_SIZE);
            RegInfo->BufferSize = TEST_REG_INFO_SIZE;
            RegInfo->GuidCount = 1;
            RegInfo->WmiRegGuid[0].Guid = TestGuid;
            RegInfo->WmiRegGuid[0].Flags = WMIREG_FLAG_INSTANCE_BASENAME;
            RegInfo->WmiRegGuid[0].InstanceCount = TEST_INSTANCES;
            RegInfo->WmiRegGuid[0].BaseNameOffset = TEST_NAME_OFFSET;
            Name = (PUSHORT)((PUCHAR)RegInfo + TEST_NAME_OFFSET);
            *Name = TEST_NAME_LENGTH;
            RtlCopyMemory(Name + 1, TestBaseName, TEST_NAME_LENGTH);
            Irp->IoStatus.Information = TEST_REG_INFO_SIZE;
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
TestQuery(VOID)
{
    PVOID DataBlock = NULL;
    LARGE_INTEGER Delay;
    PWNODE_ALL_DATA Node;
    PULONG NameOffsets;
    WCHAR Expected[16];
    NTSTATUS Status;
    ULONG Size, i;
    PUSHORT Name;

    /* The driver has answered, but the kernel may still be busy with the answer */
    Delay.QuadPart = -10 * 1000 * 50;
    for (i = 0; i < 100; i++)
    {
        Size = 0;
        Status = IoWMIOpenBlock(&TestGuid, WMIGUID_QUERY, &DataBlock);
        if (NT_SUCCESS(Status))
        {
            Status = IoWMIQueryAllData(DataBlock, &Size, NULL);
            if (Status == STATUS_BUFFER_TOO_SMALL)
                break;

            ObDereferenceObject(DataBlock);
            DataBlock = NULL;
        }

        KeDelayExecutionThread(KernelMode, FALSE, &Delay);
    }

    ok_eq_hex(Status, STATUS_BUFFER_TOO_SMALL);
    if (skip(DataBlock != NULL, "No data block\n"))
        return;

    ok(Size > TEST_NODE_SIZE, "Size = %lu\n", Size);

    Node = ExAllocatePoolWithTag(NonPagedPool, Size, 'WtmK');
    if (skip(Node != NULL, "Out of memory\n"))
    {
        ObDereferenceObject(DataBlock);
        return;
    }

    Status = IoWMIQueryAllData(DataBlock, &Size, Node);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
    {
        ok(IsEqualGUID(&Node->WnodeHeader.Guid, &TestGuid), "Wrong GUID\n");
        ok_eq_ulong(Node->WnodeHeader.Linkage, 0UL);
        ok_eq_ulong(Node->InstanceCount, (ULONG)TEST_INSTANCES);
        ok(Node->OffsetInstanceNameOffsets != 0, "No instance names\n");

        NameOffsets = (PULONG)((PUCHAR)Node + Node->OffsetInstanceNameOffsets);
        for (i = 0; i < TEST_INSTANCES; i++)
        {
            ok_eq_ulong(((PULONG)(Node + 1))[i], 0x1000 + i);

            if (Node->OffsetInstanceNameOffsets)
            {
                Name = (PUSHORT)((PUCHAR)Node + NameOffsets[i]);
                RtlStringCbPrintfW(Expected, sizeof(Expected), L"%ws%lu", TestBaseName, i);
                ok_eq_ulong((ULONG)*Name, (ULONG)((wcslen(Expected) + 1) * sizeof(WCHAR)));
                ok_eq_wstr((PWSTR)(Name + 1), Expected);
            }
        }
    }

    ExFreePoolWithTag(Node, 'WtmK');
    ObDereferenceObject(DataBlock);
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

    TestQuery();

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

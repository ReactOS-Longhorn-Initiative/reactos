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

/* The method doubles its input and returns it together with the instance index */
#define TEST_ITEM_ID 3
#define TEST_METHOD_ID 7
#define TEST_RESULT_SIZE (2 * sizeof(ULONG))
#define TEST_VERSION 5

static UNICODE_STRING DynamicName = RTL_CONSTANT_STRING(L"KmtDynamic");
static ULONG InstanceValues[TEST_INSTANCES];
static ULONG InstanceRequests;
static BOOLEAN IsDynamic;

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
VOID
SetTooSmall(
    _Out_ PWNODE_TOO_SMALL TooSmall,
    _In_ ULONG SizeNeeded,
    _Out_ PULONG_PTR Information)
{
    TooSmall->WnodeHeader.BufferSize = sizeof(*TooSmall);
    TooSmall->WnodeHeader.Flags |= WNODE_FLAG_TOO_SMALL;
    TooSmall->SizeNeeded = SizeNeeded;
    *Information = sizeof(*TooSmall);
}

static
NTSTATUS
AnswerInstanceRequest(
    _In_ PIO_STACK_LOCATION IoStack,
    _Out_ PULONG_PTR Information)
{
    PWNODE_SINGLE_INSTANCE Instance = IoStack->Parameters.WMI.Buffer;
    ULONG BufferSize = IoStack->Parameters.WMI.BufferSize;
    PWNODE_SINGLE_ITEM Item = (PWNODE_SINGLE_ITEM)Instance;
    PWNODE_METHOD_ITEM Method = (PWNODE_METHOD_ITEM)Instance;
    ULONG Index = Instance->InstanceIndex;
    UNICODE_STRING Name;
    PUSHORT Counted;
    PULONG Values;

    *Information = 0;
    InstanceRequests++;

    ok(IsEqualGUID(&Instance->WnodeHeader.Guid, &TestGuid), "Wrong GUID in the node\n");
    ok_eq_ulong(Instance->WnodeHeader.ProviderId,
                IoWMIDeviceObjectToProviderId(Request.DeviceObject));

    Counted = (PUSHORT)((PUCHAR)Instance + Instance->OffsetInstanceName);
    Name.Buffer = (PWCH)(Counted + 1);
    Name.Length = Name.MaximumLength = *Counted;

    if (IsDynamic)
    {
        ok(!(Instance->WnodeHeader.Flags & WNODE_FLAG_STATIC_INSTANCE_NAMES),
           "WNODE_FLAG_STATIC_INSTANCE_NAMES is set\n");
        if (!RtlEqualUnicodeString(&Name, &DynamicName, FALSE))
            return STATUS_WMI_INSTANCE_NOT_FOUND;

        Index = 0;
    }
    else
    {
        ok(!!(Instance->WnodeHeader.Flags & WNODE_FLAG_STATIC_INSTANCE_NAMES),
           "WNODE_FLAG_STATIC_INSTANCE_NAMES is not set\n");
    }

    ok(Index < TEST_INSTANCES, "Index = %lu\n", Index);
    if (Index >= TEST_INSTANCES)
        return STATUS_WMI_INSTANCE_NOT_FOUND;

    switch (IoStack->MinorFunction)
    {
        case IRP_MN_QUERY_SINGLE_INSTANCE:
            ok(!!(Instance->WnodeHeader.Flags & WNODE_FLAG_SINGLE_INSTANCE), "Wrong flags\n");
            ok_eq_ulong(Instance->DataBlockOffset % 8, 0UL);

            if (BufferSize < Instance->DataBlockOffset + sizeof(ULONG))
            {
                SetTooSmall((PWNODE_TOO_SMALL)Instance,
                            Instance->DataBlockOffset + sizeof(ULONG),
                            Information);
                return STATUS_SUCCESS;
            }

            Instance->SizeDataBlock = sizeof(ULONG);
            *(PULONG)((PUCHAR)Instance + Instance->DataBlockOffset) = InstanceValues[Index];
            Instance->WnodeHeader.BufferSize = Instance->DataBlockOffset + sizeof(ULONG);
            *Information = Instance->WnodeHeader.BufferSize;
            return STATUS_SUCCESS;

        case IRP_MN_CHANGE_SINGLE_INSTANCE:
            ok(!!(Instance->WnodeHeader.Flags & WNODE_FLAG_SINGLE_INSTANCE), "Wrong flags\n");
            ok_eq_ulong(Instance->WnodeHeader.Version, (ULONG)TEST_VERSION);
            ok_eq_ulong(Instance->DataBlockOffset % 8, 0UL);
            if (Instance->SizeDataBlock != sizeof(ULONG))
                return STATUS_WMI_SET_FAILURE;

            InstanceValues[Index] = *(PULONG)((PUCHAR)Instance + Instance->DataBlockOffset);
            return STATUS_SUCCESS;

        case IRP_MN_CHANGE_SINGLE_ITEM:
            ok(!!(Item->WnodeHeader.Flags & WNODE_FLAG_SINGLE_ITEM), "Wrong flags\n");
            ok_eq_ulong(Item->WnodeHeader.Version, (ULONG)TEST_VERSION);
            if (Item->ItemId != TEST_ITEM_ID)
                return STATUS_WMI_ITEMID_NOT_FOUND;

            ok_eq_ulong(Item->SizeDataItem, (ULONG)sizeof(ULONG));
            InstanceValues[Index] = *(PULONG)((PUCHAR)Item + Item->DataBlockOffset);
            return STATUS_SUCCESS;

        case IRP_MN_EXECUTE_METHOD:
            ok(!!(Method->WnodeHeader.Flags & WNODE_FLAG_METHOD_ITEM), "Wrong flags\n");
            if (Method->MethodId != TEST_METHOD_ID)
                return STATUS_WMI_ITEMID_NOT_FOUND;

            ok_eq_ulong(Method->SizeDataBlock, (ULONG)sizeof(ULONG));
            if (BufferSize < Method->DataBlockOffset + TEST_RESULT_SIZE)
            {
                SetTooSmall((PWNODE_TOO_SMALL)Method,
                            Method->DataBlockOffset + TEST_RESULT_SIZE,
                            Information);
                return STATUS_SUCCESS;
            }

            Values = (PULONG)((PUCHAR)Method + Method->DataBlockOffset);
            Values[0] *= 2;
            Values[1] = Index;
            Method->SizeDataBlock = TEST_RESULT_SIZE;
            Method->WnodeHeader.BufferSize = Method->DataBlockOffset + TEST_RESULT_SIZE;
            *Information = Method->WnodeHeader.BufferSize;
            return STATUS_SUCCESS;
    }

    return STATUS_INVALID_DEVICE_REQUEST;
}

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
            SetTooSmall((PWNODE_TOO_SMALL)Node, TEST_NODE_SIZE, &Irp->IoStatus.Information);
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
        ((IoStack->MinorFunction == IRP_MN_QUERY_SINGLE_INSTANCE) ||
         (IoStack->MinorFunction == IRP_MN_CHANGE_SINGLE_INSTANCE) ||
         (IoStack->MinorFunction == IRP_MN_CHANGE_SINGLE_ITEM) ||
         (IoStack->MinorFunction == IRP_MN_EXECUTE_METHOD)) &&
        IsEqualGUID(IoStack->Parameters.WMI.DataPath, &TestGuid))
    {
        ok_eq_pointer((PVOID)IoStack->Parameters.WMI.ProviderId, DeviceObject);
        Status = AnswerInstanceRequest(IoStack, &Irp->IoStatus.Information);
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
            RegInfo->WmiRegGuid[0].Flags = IsDynamic ? 0 : WMIREG_FLAG_INSTANCE_BASENAME;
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
NTSTATUS
QueryInstance(
    _In_ PVOID DataBlock,
    _In_ PUNICODE_STRING Name,
    _Out_ PULONG Value)
{
    ULONG64 Buffer[32];
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Buffer;
    ULONG Size = sizeof(Buffer);
    NTSTATUS Status;

    *Value = MAXULONG;
    Status = IoWMIQuerySingleInstance(DataBlock, Name, &Size, Buffer);
    if (NT_SUCCESS(Status))
    {
        ok_eq_ulong(Instance->SizeDataBlock, (ULONG)sizeof(*Value));
        ok_eq_ulong(Size, Instance->WnodeHeader.BufferSize);
        ok(Instance->DataBlockOffset + sizeof(*Value) <= Size, "Bad offset\n");
        if (Instance->DataBlockOffset + sizeof(*Value) <= Size)
            *Value = *(PULONG)((PUCHAR)Buffer + Instance->DataBlockOffset);
    }

    return Status;
}

static
VOID
CheckNoInstance(
    _In_ PVOID DataBlock,
    _In_ PUNICODE_STRING Name,
    _In_ NTSTATUS InstanceStatus,
    _In_ NTSTATUS ItemStatus)
{
    ULONG Value = 1, Size = sizeof(Value);
    NTSTATUS Status;

    Status = QueryInstance(DataBlock, Name, &Value);
    ok_eq_hex(Status, InstanceStatus);
    Status = IoWMISetSingleInstance(DataBlock, Name, TEST_VERSION, sizeof(Value), &Value);
    ok_eq_hex(Status, InstanceStatus);
    Status = IoWMISetSingleItem(DataBlock, Name, TEST_ITEM_ID, TEST_VERSION, sizeof(Value), &Value);
    ok_eq_hex(Status, ItemStatus);
    Status = IoWMIExecuteMethod(DataBlock,
                                Name,
                                TEST_METHOD_ID,
                                sizeof(Value),
                                &Size,
                                (PUCHAR)&Value);
    ok_eq_hex(Status, ItemStatus);
}

static
VOID
TestInstance(
    _In_ PVOID DataBlock,
    _In_ PUNICODE_STRING Name,
    _In_ ULONG Index)
{
    ULONG Values[4], Value, Size, Needed;
    NTSTATUS Status;

    /* Both without a buffer and with a short one we get the size */
    Needed = 0;
    Status = IoWMIQuerySingleInstance(DataBlock, Name, &Needed, NULL);
    ok_eq_hex(Status, STATUS_BUFFER_TOO_SMALL);
    ok(Needed > FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData) + Name->Length,
       "Needed = %lu\n", Needed);
    Size = sizeof(Values);
    Status = IoWMIQuerySingleInstance(DataBlock, Name, &Size, Values);
    ok_eq_hex(Status, STATUS_BUFFER_TOO_SMALL);
    ok_eq_ulong(Size, Needed);

    Value = 0x2000 + Index;
    Status = IoWMISetSingleInstance(DataBlock, Name, TEST_VERSION, sizeof(Value), &Value);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = QueryInstance(DataBlock, Name, &Value);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(Value, 0x2000 + Index);

    /* The status of the driver comes back unchanged */
    Status = IoWMISetSingleInstance(DataBlock, Name, TEST_VERSION, 1, &Value);
    ok_eq_hex(Status, STATUS_WMI_SET_FAILURE);

    Value = 0x3000 + Index;
    Status = IoWMISetSingleItem(DataBlock, Name, TEST_ITEM_ID, TEST_VERSION, sizeof(Value), &Value);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = QueryInstance(DataBlock, Name, &Value);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(Value, 0x3000 + Index);

    Status = IoWMISetSingleItem(DataBlock,
                                Name,
                                TEST_ITEM_ID + 1,
                                TEST_VERSION,
                                sizeof(Value),
                                &Value);
    ok_eq_hex(Status, STATUS_WMI_ITEMID_NOT_FOUND);

    Values[0] = 21;
    Size = sizeof(Values);
    Status = IoWMIExecuteMethod(DataBlock,
                                Name,
                                TEST_METHOD_ID,
                                sizeof(Values[0]),
                                &Size,
                                (PUCHAR)Values);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(Size, (ULONG)TEST_RESULT_SIZE);
    ok_eq_ulong(Values[0], 42UL);
    ok_eq_ulong(Values[1], Index);

    /* Not enough room for the result */
    Values[0] = 21;
    Size = sizeof(Values[0]);
    Status = IoWMIExecuteMethod(DataBlock,
                                Name,
                                TEST_METHOD_ID,
                                sizeof(Values[0]),
                                &Size,
                                (PUCHAR)Values);
    ok_eq_hex(Status, STATUS_BUFFER_TOO_SMALL);
    ok_eq_ulong(Size, (ULONG)TEST_RESULT_SIZE);
    ok_eq_ulong(Values[0], 21UL);

    Size = sizeof(Values);
    Status = IoWMIExecuteMethod(DataBlock,
                                Name,
                                TEST_METHOD_ID + 1,
                                sizeof(Values[0]),
                                &Size,
                                (PUCHAR)Values);
    ok_eq_hex(Status, STATUS_WMI_ITEMID_NOT_FOUND);
}

static
VOID
TestStaticInstances(
    _In_ PVOID DataBlock)
{
    static UNICODE_STRING Names[] =
    {
        RTL_CONSTANT_STRING(L"KmtWmi0"),
        RTL_CONSTANT_STRING(L"KMTwmi1"),
    };
    static UNICODE_STRING BadNames[] =
    {
        RTL_CONSTANT_STRING(L""),
        RTL_CONSTANT_STRING(L"KmtWmi"),
        RTL_CONSTANT_STRING(L"KmtWmi2"),
        RTL_CONSTANT_STRING(L"KmtWmi01"),
        RTL_CONSTANT_STRING(L"KmtWmi0 "),
        RTL_CONSTANT_STRING(L"KmtWmi-0"),
        RTL_CONSTANT_STRING(L"mtWmi0"),
    };
    ULONG i;

    for (i = 0; i < RTL_NUMBER_OF(Names); i++)
        TestInstance(DataBlock, &Names[i], i);

    /* The driver must not be bothered with names that it doesn't have */
    InstanceRequests = 0;
    for (i = 0; i < RTL_NUMBER_OF(BadNames); i++)
    {
        CheckNoInstance(DataBlock,
                        &BadNames[i],
                        STATUS_WMI_INSTANCE_NOT_FOUND,
                        STATUS_WMI_ITEMID_NOT_FOUND);
    }
    ok_eq_ulong(InstanceRequests, 0UL);
}

static
VOID
TestDynamicInstances(
    _In_ PVOID DataBlock)
{
    static UNICODE_STRING BadName = RTL_CONSTANT_STRING(L"KmtWmi0");
    LARGE_INTEGER Delay;
    NTSTATUS Status = STATUS_UNSUCCESSFUL;
    ULONG Value, i;

    /* From here on the driver makes up the names */
    IsDynamic = TRUE;
    Status = IoWMIRegistrationControl(Request.DeviceObject, WMIREG_ACTION_UPDATE_GUIDS);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CheckRequest(WMIUPDATE, FALSE);

    Delay.QuadPart = -10 * 1000 * 50;
    for (i = 0; i < 100; i++)
    {
        Status = QueryInstance(DataBlock, &DynamicName, &Value);
        if (NT_SUCCESS(Status))
            break;

        KeDelayExecutionThread(KernelMode, FALSE, &Delay);
    }
    ok_eq_hex(Status, STATUS_SUCCESS);

    TestInstance(DataBlock, &DynamicName, 0);

    InstanceRequests = 0;
    CheckNoInstance(DataBlock,
                    &BadName,
                    STATUS_WMI_INSTANCE_NOT_FOUND,
                    STATUS_WMI_ITEMID_NOT_FOUND);
    ok_eq_ulong(InstanceRequests, 4UL);
}

static
VOID
TestRequests(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PDRIVER_DISPATCH OldDispatch = KmtDriverObject->MajorFunction[IRP_MJ_SYSTEM_CONTROL];
    PVOID DataBlock = NULL;
    NTSTATUS Status;

    IsDynamic = FALSE;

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

    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_QUERY | WMIGUID_SET | WMIGUID_EXECUTE, &DataBlock);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (!skip(NT_SUCCESS(Status), "No data block\n"))
    {
        TestStaticInstances(DataBlock);
        TestDynamicInstances(DataBlock);
    }

    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_DEREGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);

    if (DataBlock)
    {
        CheckNoInstance(DataBlock,
                        &DynamicName,
                        STATUS_WMI_GUID_DISCONNECTED,
                        STATUS_WMI_GUID_DISCONNECTED);
        ObDereferenceObject(DataBlock);
    }

    /* Queries need a provider, events don't */
    DataBlock = NULL;
    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_QUERY, &DataBlock);
    ok_eq_hex(Status, STATUS_WMI_GUID_NOT_FOUND);
    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_NOTIFICATION, &DataBlock);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
        ObDereferenceObject(DataBlock);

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

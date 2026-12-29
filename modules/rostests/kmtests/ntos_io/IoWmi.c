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
static const GUID CallbackGuid =
    { 0x3b0d1c53, 0x7e44, 0x4f19, { 0x9a, 0x26, 0x51, 0xc8, 0x0e, 0x7d, 0x43, 0xb2 } };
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
static LONG EventsOn;
static LONG CollectionsOn;
static NTSTATUS CallbackStatus;
static ULONG CallbackFlags;
static ULONG CallbackRequests;

/* What the last event looked like to a listener */
typedef struct _TEST_LISTENER
{
    KEVENT Event;
    ULONG Count;
    ULONG Size;
    ULONG64 Buffer[64];
} TEST_LISTENER, *PTEST_LISTENER;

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
        ((IoStack->MinorFunction == IRP_MN_ENABLE_EVENTS) ||
         (IoStack->MinorFunction == IRP_MN_DISABLE_EVENTS)))
    {
        ok(IsEqualGUID(IoStack->Parameters.WMI.DataPath, &TestGuid), "Wrong GUID\n");
        ok_eq_pointer((PVOID)IoStack->Parameters.WMI.ProviderId, DeviceObject);
        if (IoStack->MinorFunction == IRP_MN_ENABLE_EVENTS)
            InterlockedIncrement(&EventsOn);
        else
            InterlockedDecrement(&EventsOn);
        Status = STATUS_SUCCESS;
    }

    if ((DeviceObject == Request.DeviceObject) &&
        ((IoStack->MinorFunction == IRP_MN_ENABLE_COLLECTION) ||
         (IoStack->MinorFunction == IRP_MN_DISABLE_COLLECTION)))
    {
        ok(IsEqualGUID(IoStack->Parameters.WMI.DataPath, &TestGuid), "Wrong GUID\n");
        if (IoStack->MinorFunction == IRP_MN_ENABLE_COLLECTION)
            InterlockedIncrement(&CollectionsOn);
        else
            InterlockedDecrement(&CollectionsOn);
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
            RegInfo->WmiRegGuid[0].Flags = WMIREG_FLAG_EXPENSIVE;
            if (!IsDynamic)
                RegInfo->WmiRegGuid[0].Flags |= WMIREG_FLAG_INSTANCE_BASENAME;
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

/* Counts the nodes of an answer and checks that they stay inside of it */
static
ULONG
CountNodes(
    _In_ PWNODE_HEADER Wnode,
    _In_ ULONG Size)
{
    ULONG Count = 1, Offset = 0;

    for (;;)
    {
        ok(Offset + Wnode->BufferSize <= Size, "Node %lu ends after the answer\n", Count);
        ok(IsEqualGUID(&Wnode->Guid, &TestGuid), "Node %lu has the wrong GUID\n", Count);
        ok_eq_ulong(Wnode->Linkage % 8, 0UL);
        if (!Wnode->Linkage || (Wnode->Linkage > Size - Offset - sizeof(*Wnode)))
            return Count;

        Offset += Wnode->Linkage;
        Wnode = (PWNODE_HEADER)((PUCHAR)Wnode + Wnode->Linkage);
        Count++;
    }
}

static
VOID
TestMultiple(
    _In_ PVOID DataBlock)
{
    UNICODE_STRING Names[] =
    {
        RTL_CONSTANT_STRING(L"KmtWmi1"),
        RTL_CONSTANT_STRING(L"KmtWmi7"),
        RTL_CONSTANT_STRING(L"KmtWmi0"),
    };
    PVOID Objects[3] = { DataBlock, DataBlock, DataBlock };
    ULONG Single = 0, Size, Needed;
    PWNODE_SINGLE_INSTANCE Instance;
    NTSTATUS Status;
    PVOID Buffer;

    /* The parameters */
    Size = 0;
    Status = IoWMIQueryAllDataMultiple(NULL, 1, &Size, NULL);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIQueryAllDataMultiple(Objects, 0, &Size, NULL);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIQueryAllDataMultiple(Objects, 1, NULL, NULL);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIQuerySingleInstanceMultiple(NULL, Names, 1, &Size, NULL);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIQuerySingleInstanceMultiple(Objects, NULL, 1, &Size, NULL);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIQuerySingleInstanceMultiple(Objects, Names, 0, &Size, NULL);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);
    Status = IoWMIQuerySingleInstanceMultiple(Objects, Names, 1, NULL, NULL);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);

    /* All data */
    Status = IoWMIQueryAllData(DataBlock, &Single, NULL);
    ok_eq_hex(Status, STATUS_BUFFER_TOO_SMALL);
    Needed = 0;
    Status = IoWMIQueryAllDataMultiple(Objects, 3, &Needed, NULL);
    ok_eq_hex(Status, STATUS_BUFFER_TOO_SMALL);
    ok(Needed >= 3 * Single, "Needed = %lu, Single = %lu\n", Needed, Single);

    Buffer = ExAllocatePoolWithTag(NonPagedPool, Needed, 'WtmK');
    if (skip(Buffer != NULL, "Out of memory\n"))
        return;

    Size = Needed;
    Status = IoWMIQueryAllDataMultiple(Objects, 3, &Size, Buffer);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok(Size <= Needed, "Size = %lu\n", Size);
    if (NT_SUCCESS(Status))
        ok_eq_ulong(CountNodes(Buffer, Size), 3UL);

    /* Enough for the first ones is not enough */
    Size = Needed - 8;
    Status = IoWMIQueryAllDataMultiple(Objects, 3, &Size, Buffer);
    ok_eq_hex(Status, STATUS_BUFFER_TOO_SMALL);
    ok(Size > Needed - 8, "Size = %lu\n", Size);

    /* Single instances, the one that doesn't exist is left out */
    InstanceValues[0] = 0x5000;
    InstanceValues[1] = 0x5001;
    Size = Needed;
    Status = IoWMIQuerySingleInstanceMultiple(Objects, Names, 3, &Size, Buffer);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status) && (CountNodes(Buffer, Size) == 2))
    {
        Instance = Buffer;
        ok_eq_ulong(*(PULONG)((PUCHAR)Instance + Instance->DataBlockOffset), 0x5001UL);
        Instance = (PWNODE_SINGLE_INSTANCE)((PUCHAR)Instance + Instance->WnodeHeader.Linkage);
        ok_eq_ulong(*(PULONG)((PUCHAR)Instance + Instance->DataBlockOffset), 0x5000UL);
    }
    else
    {
        ok(0, "Expected two instances\n");
    }

    Size = 0;
    Status = IoWMIQuerySingleInstanceMultiple(Objects, Names, 3, &Size, NULL);
    ok_eq_hex(Status, STATUS_BUFFER_TOO_SMALL);
    ok(Size > 2 * FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData), "Size = %lu\n", Size);

    Size = Needed;
    Status = IoWMIQuerySingleInstanceMultiple(Objects, &Names[1], 1, &Size, Buffer);
    ok_eq_hex(Status, STATUS_WMI_GUID_NOT_FOUND);

    ExFreePoolWithTag(Buffer, 'WtmK');
}

/* The first disk stands in for any device that Plug and Play knows */
static
VOID
TestDeviceNames(
    _In_ PVOID DataBlock)
{
    UNICODE_STRING DiskName = RTL_CONSTANT_STRING(L"\\Device\\Harddisk0\\DR0");
    UNICODE_STRING BadLink = RTL_CONSTANT_STRING(L"\\??\\KmtWmi#NoSuchInterface");
    PDEVICE_OBJECT DiskDevice, PhysicalDevice;
    PFILE_OBJECT FileObject;
    UNICODE_STRING Name;
    NTSTATUS Status;

    Status = IoGetDeviceObjectPointer(&DiskName, FILE_READ_ATTRIBUTES, &FileObject, &DiskDevice);
    if (skip(NT_SUCCESS(Status), "No disk: 0x%lx\n", Status))
        return;

    PhysicalDevice = IoGetDeviceAttachmentBaseRef(DiskDevice);

    RtlZeroMemory(&Name, sizeof(Name));
    Status = IoWMISuggestInstanceName(PhysicalDevice, NULL, FALSE, &Name);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
    {
        ok(Name.Length != 0, "The name is empty\n");
        ok_eq_uint(Name.Length % sizeof(WCHAR), 0);
        ok(Name.MaximumLength > Name.Length, "The name has no terminator\n");
        ok_eq_uint(Name.Buffer[Name.Length / sizeof(WCHAR)], UNICODE_NULL);
        ExFreePool(Name.Buffer);
    }

    Status = IoWMISuggestInstanceName(PhysicalDevice, &BadLink, TRUE, &Name);
    ok(!NT_SUCCESS(Status), "Status = 0x%lx\n", Status);

    /* The disk has nothing to do with our data block */
    Status = IoWMIDeviceObjectToInstanceName(DataBlock, DiskDevice, &Name);
    ok_eq_hex(Status, STATUS_WMI_INSTANCE_NOT_FOUND);

    ObDereferenceObject(PhysicalDevice);
    ObDereferenceObject(FileObject);
}

static
VOID
TestInstanceNames(
    _In_ PVOID DataBlock)
{
    UNICODE_STRING BadLink = RTL_CONSTANT_STRING(L"\\??\\KmtWmi#NoSuchInterface");
    GUID Guid = TestGuid;
    ULONG FirstId, NextId;
    UNICODE_STRING Name;
    NTSTATUS Status;

    /* The IDs go on where the last driver stopped, and every GUID has its own */
    FirstId = NextId = MAXULONG;
    Status = IoWMIAllocateInstanceIds(&Guid, 3, &FirstId);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = IoWMIAllocateInstanceIds(&Guid, 1, &NextId);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(NextId, FirstId + 3);
    Status = IoWMIAllocateInstanceIds(&Guid, 0, &NextId);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(NextId, FirstId + 4);
    Guid.Data1 ^= (ULONG)(ULONG_PTR)&Guid ^ KeQueryTimeIncrement() ^ 0x55555555;
    Status = IoWMIAllocateInstanceIds(&Guid, 5, &NextId);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = IoWMIAllocateInstanceIds(&Guid, 1, &FirstId);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(FirstId, NextId + 5);

    /* There is nothing to take a name from */
    RtlFillMemory(&Name, sizeof(Name), 0x55);
    Status = IoWMISuggestInstanceName(NULL, NULL, FALSE, &Name);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER_MIX);
    ok_eq_pointer(Name.Buffer, NULL);
    ok_eq_uint(Name.Length, 0);
    Status = IoWMISuggestInstanceName(NULL, &BadLink, FALSE, &Name);
    ok(!NT_SUCCESS(Status), "Status = 0x%lx\n", Status);

    Status = IoWMIHandleToInstanceName(DataBlock, NULL, &Name);
    ok_eq_hex(Status, STATUS_INVALID_HANDLE);
    Status = IoWMIHandleToInstanceName(DataBlock, NtCurrentProcess(), &Name);
    ok_eq_hex(Status, STATUS_OBJECT_TYPE_MISMATCH);
}

/* The kernel may turn events on or off from a worker thread */
static
VOID
CheckEventsOn(
    _In_ LONG Expected)
{
    LARGE_INTEGER Delay;
    ULONG i;

    Delay.QuadPart = -10 * 1000 * 50;
    for (i = 0; (i < 100) && (EventsOn != Expected); i++)
        KeDelayExecutionThread(KernelMode, FALSE, &Delay);

    ok_eq_long(EventsOn, Expected);
}

static
VOID
CheckCollectionsOn(
    _In_ LONG Expected)
{
    LARGE_INTEGER Delay;
    ULONG i;

    Delay.QuadPart = -10 * 1000 * 50;
    for (i = 0; (i < 100) && (CollectionsOn != Expected); i++)
        KeDelayExecutionThread(KernelMode, FALSE, &Delay);

    ok_eq_long(CollectionsOn, Expected);
}

static FWMI_NOTIFICATION_CALLBACK TestListenerCallback;

static
VOID
NTAPI
TestListenerCallback(
    PVOID Wnode,
    PVOID Context)
{
    PWNODE_HEADER Header = Wnode;
    PTEST_LISTENER Listener = Context;

    ok_irql(PASSIVE_LEVEL);
    Listener->Count++;
    Listener->Size = Header->BufferSize;
    RtlZeroMemory(Listener->Buffer, sizeof(Listener->Buffer));
    RtlCopyMemory(Listener->Buffer, Wnode, min(Listener->Size, sizeof(Listener->Buffer)));
    KeSetEvent(&Listener->Event, IO_NO_INCREMENT, FALSE);
}

static
PVOID
OpenListener(
    _Out_ PTEST_LISTENER Listener)
{
    PVOID Object = NULL;
    NTSTATUS Status;

    RtlZeroMemory(Listener, sizeof(*Listener));
    KeInitializeEvent(&Listener->Event, SynchronizationEvent, FALSE);

    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_NOTIFICATION, &Object);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (!NT_SUCCESS(Status))
        return NULL;

    Status = IoWMISetNotificationCallback(Object, TestListenerCallback, Listener);
    ok_eq_hex(Status, STATUS_SUCCESS);
    return Object;
}

static
BOOLEAN
WaitForListener(
    _Inout_ PTEST_LISTENER Listener,
    _In_ LONG Milliseconds)
{
    LARGE_INTEGER Timeout;

    Timeout.QuadPart = Milliseconds * -10000LL;
    return KeWaitForSingleObject(&Listener->Event,
                                 Executive,
                                 KernelMode,
                                 FALSE,
                                 &Timeout) == STATUS_SUCCESS;
}

/* The kernel frees the event once it is written */
static
PVOID
AllocateEvent(
    _In_ ULONG Size,
    _In_ ULONG Flags)
{
    PWNODE_HEADER Wnode;

    Wnode = ExAllocatePoolWithTag(NonPagedPool, Size, 'WtmK');
    if (skip(Wnode != NULL, "Out of memory\n"))
        return NULL;

    RtlZeroMemory(Wnode, Size);
    Wnode->BufferSize = Size;
    Wnode->ProviderId = IoWMIDeviceObjectToProviderId(Request.DeviceObject);
    Wnode->Guid = TestGuid;
    Wnode->Flags = WNODE_FLAG_EVENT_ITEM | Flags;
    KeQuerySystemTime(&Wnode->TimeStamp);
    return Wnode;
}

static
VOID
WriteEvent(
    _In_ PVOID Wnode,
    _In_ BOOLEAN IsRaised)
{
    KIRQL OldIrql = PASSIVE_LEVEL;
    NTSTATUS Status;

    if (IsRaised)
        KeRaiseIrql(DISPATCH_LEVEL, &OldIrql);
    Status = IoWMIWriteEvent(Wnode);
    if (IsRaised)
        KeLowerIrql(OldIrql);

    ok_eq_hex(Status, STATUS_SUCCESS);
    if (!NT_SUCCESS(Status))
        ExFreePoolWithTag(Wnode, 'WtmK');
}

static
VOID
CheckEventName(
    _In_ PTEST_LISTENER Listener,
    _In_ ULONG NameOffset,
    _In_ PCWSTR Expected)
{
    PUSHORT Counted;
    WCHAR Name[16];

    ok(NameOffset != 0, "The event has no name\n");
    ok(NameOffset + sizeof(USHORT) <= Listener->Size, "NameOffset = %lu\n", NameOffset);
    if (!NameOffset || (NameOffset + sizeof(USHORT) > Listener->Size))
        return;

    Counted = (PUSHORT)((PUCHAR)Listener->Buffer + NameOffset);
    ok(NameOffset + sizeof(USHORT) + *Counted <= Listener->Size, "Length = %u\n", *Counted);

    RtlZeroMemory(Name, sizeof(Name));
    RtlCopyMemory(Name, Counted + 1, min(*Counted, sizeof(Name) - sizeof(UNICODE_NULL)));
    ok_eq_wstr(Name, Expected);
}

static
VOID
WriteInstanceEvent(
    _In_ ULONG Index,
    _In_ ULONG Value,
    _In_ BOOLEAN IsRaised)
{
    ULONG DataOffset = ALIGN_UP_BY(FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData), 8);
    PWNODE_SINGLE_INSTANCE Instance;

    Instance = AllocateEvent(DataOffset + sizeof(Value),
                             WNODE_FLAG_SINGLE_INSTANCE | WNODE_FLAG_STATIC_INSTANCE_NAMES);
    if (!Instance)
        return;

    Instance->InstanceIndex = Index;
    Instance->DataBlockOffset = DataOffset;
    Instance->SizeDataBlock = sizeof(Value);
    *(PULONG)((PUCHAR)Instance + DataOffset) = Value;
    WriteEvent(Instance, IsRaised);
}

static
VOID
CheckInstanceEvent(
    _Inout_ PTEST_LISTENER Listener,
    _In_ PCWSTR Name,
    _In_ ULONG Value)
{
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Listener->Buffer;
    BOOLEAN IsWritten = WaitForListener(Listener, 10000);

    ok(IsWritten, "No event\n");
    if (!IsWritten)
        return;

    ok(IsEqualGUID(&Instance->WnodeHeader.Guid, &TestGuid), "Wrong GUID\n");
    ok(!!(Instance->WnodeHeader.Flags & WNODE_FLAG_EVENT_ITEM), "No WNODE_FLAG_EVENT_ITEM\n");
    ok(!!(Instance->WnodeHeader.Flags & WNODE_FLAG_SINGLE_INSTANCE), "Wrong flags\n");
    ok_eq_ulong(Instance->WnodeHeader.Linkage, 0UL);
    ok_eq_ulong(Instance->SizeDataBlock, (ULONG)sizeof(Value));
    ok(Instance->DataBlockOffset + sizeof(Value) <= Listener->Size, "Bad offset\n");
    if (Instance->DataBlockOffset + sizeof(Value) <= Listener->Size)
        ok_eq_ulong(*(PULONG)((PUCHAR)Instance + Instance->DataBlockOffset), Value);
    CheckEventName(Listener, Instance->OffsetInstanceName, Name);
}

static
VOID
TestStaticEvents(
    _Inout_ PTEST_LISTENER Listener)
{
    PWNODE_EVENT_REFERENCE Reference;
    PWNODE_SINGLE_INSTANCE Instance;
    PWNODE_ALL_DATA AllData;
    PULONG NameOffsets;
    BOOLEAN IsWritten;

    WriteInstanceEvent(0, 0x4000, FALSE);
    CheckInstanceEvent(Listener, L"KmtWmi0", 0x4000);
    WriteInstanceEvent(1, 0x4001, TRUE);
    CheckInstanceEvent(Listener, L"KmtWmi1", 0x4001);

    /* The event still arrives if its index is wrong, only without a name */
    WriteInstanceEvent(TEST_INSTANCES, 0x4002, FALSE);
    IsWritten = WaitForListener(Listener, 10000);
    ok(IsWritten, "No event\n");
    Instance = (PWNODE_SINGLE_INSTANCE)Listener->Buffer;
    ok_eq_ulong(Instance->OffsetInstanceName, 0UL);

    /* All instances at once */
    AllData = AllocateEvent(TEST_NODE_SIZE,
                            WNODE_FLAG_ALL_DATA |
                            WNODE_FLAG_FIXED_INSTANCE_SIZE |
                            WNODE_FLAG_STATIC_INSTANCE_NAMES);
    if (AllData)
    {
        AllData->DataBlockOffset = sizeof(*AllData);
        AllData->InstanceCount = TEST_INSTANCES;
        AllData->FixedInstanceSize = sizeof(ULONG);
        WriteEvent(AllData, FALSE);

        IsWritten = WaitForListener(Listener, 10000);
        ok(IsWritten, "No event\n");
        AllData = (PWNODE_ALL_DATA)Listener->Buffer;
        ok_eq_ulong(AllData->InstanceCount, (ULONG)TEST_INSTANCES);
        ok(AllData->OffsetInstanceNameOffsets >= TEST_NODE_SIZE, "No names\n");
        if (IsWritten && (AllData->OffsetInstanceNameOffsets >= TEST_NODE_SIZE) &&
            (AllData->OffsetInstanceNameOffsets + 2 * sizeof(ULONG) <= Listener->Size))
        {
            NameOffsets = (PULONG)((PUCHAR)AllData + AllData->OffsetInstanceNameOffsets);
            CheckEventName(Listener, NameOffsets[0], L"KmtWmi0");
            CheckEventName(Listener, NameOffsets[1], L"KmtWmi1");
        }
    }

    /* A reference has the kernel ask for the data */
    InstanceRequests = 0;
    InstanceValues[1] = 0x4003;
    Reference = AllocateEvent(sizeof(*Reference),
                              WNODE_FLAG_EVENT_REFERENCE | WNODE_FLAG_STATIC_INSTANCE_NAMES);
    if (Reference)
    {
        Reference->TargetGuid = TestGuid;
        Reference->TargetInstanceIndex = 1;
        Reference->TargetDataBlockSize = sizeof(ULONG);
        WriteEvent(Reference, FALSE);
        CheckInstanceEvent(Listener, L"KmtWmi1", 0x4003);
        ok_eq_ulong(InstanceRequests, 1UL);
    }

    /* The driver may also say a size that is too small */
    Reference = AllocateEvent(sizeof(*Reference),
                              WNODE_FLAG_EVENT_REFERENCE | WNODE_FLAG_STATIC_INSTANCE_NAMES);
    if (Reference)
    {
        Reference->TargetGuid = TestGuid;
        Reference->TargetInstanceIndex = 1;
        WriteEvent(Reference, FALSE);
        CheckInstanceEvent(Listener, L"KmtWmi1", 0x4003);
        ok_eq_ulong(InstanceRequests, 3UL);
    }
}

static
VOID
TestDynamicEvent(
    _Inout_ PTEST_LISTENER Listener)
{
    PWNODE_EVENT_REFERENCE Reference;
    ULONG Size;
    PUSHORT Counted;

    /* The name in the reference finds the data */
    InstanceValues[0] = 0x4004;
    Size = FIELD_OFFSET(WNODE_EVENT_REFERENCE, TargetInstanceName) +
           sizeof(USHORT) + DynamicName.Length;
    Reference = AllocateEvent(Size, WNODE_FLAG_EVENT_REFERENCE);
    if (!Reference)
        return;

    Reference->TargetGuid = TestGuid;
    Reference->TargetDataBlockSize = sizeof(ULONG);
    Counted = (PUSHORT)Reference->TargetInstanceName;
    *Counted = DynamicName.Length;
    RtlCopyMemory(Counted + 1, DynamicName.Buffer, DynamicName.Length);
    WriteEvent(Reference, FALSE);
    CheckInstanceEvent(Listener, DynamicName.Buffer, 0x4004);
}

static
VOID
TestEvents(VOID)
{
    PTEST_LISTENER Listeners;
    PVOID Objects[2];
    PWNODE_HEADER Wnode;
    BOOLEAN IsWritten;
    ULONG i;

    Listeners = ExAllocatePoolWithTag(NonPagedPool, 2 * sizeof(*Listeners), 'WtmK');
    if (skip(Listeners != NULL, "Out of memory\n"))
        return;

    /* Only the first listener turns the events on */
    CheckEventsOn(0);
    Objects[0] = OpenListener(&Listeners[0]);
    CheckEventsOn(1);

    TestStaticEvents(&Listeners[0]);

    Objects[1] = OpenListener(&Listeners[1]);
    CheckEventsOn(1);

    WriteInstanceEvent(0, 0x4005, FALSE);
    CheckInstanceEvent(&Listeners[0], L"KmtWmi0", 0x4005);
    CheckInstanceEvent(&Listeners[1], L"KmtWmi0", 0x4005);

    /* Nobody listens to other events */
    Listeners[0].Count = 0;
    Wnode = AllocateEvent(sizeof(*Wnode), 0);
    if (Wnode)
    {
        Wnode->Guid.Data1++;
        WriteEvent(Wnode, FALSE);
        IsWritten = WaitForListener(&Listeners[0], 200);
        ok(!IsWritten, "Got an event of another data block\n");
    }

    /* None may get lost */
    for (i = 0; i < 50; i++)
        WriteInstanceEvent(i % TEST_INSTANCES, i, (i & 2) != 0);
    for (i = 0; (i < 100) && (Listeners[0].Count < 50); i++)
        WaitForListener(&Listeners[0], 100);
    ok_eq_ulong(Listeners[0].Count, 50UL);

    if (Objects[1])
        ObDereferenceObject(Objects[1]);
    CheckEventsOn(1);
    if (Objects[0])
        ObDereferenceObject(Objects[0]);
    CheckEventsOn(0);

    ExFreePoolWithTag(Listeners, 'WtmK');
}

static
VOID
TestRequests(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PDRIVER_DISPATCH OldDispatch = KmtDriverObject->MajorFunction[IRP_MJ_SYSTEM_CONTROL];
    PTEST_LISTENER Listener;
    PVOID DataBlock = NULL;
    PVOID EventObject = NULL;
    PVOID Object;
    NTSTATUS Status;

    IsDynamic = FALSE;
    EventsOn = 0;
    CollectionsOn = 0;

    Listener = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Listener), 'WtmK');
    if (skip(Listener != NULL, "Out of memory\n"))
        return;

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
    CheckCollectionsOn(0);

    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_QUERY | WMIGUID_SET | WMIGUID_EXECUTE, &DataBlock);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (!skip(NT_SUCCESS(Status), "No data block\n"))
    {
        CheckCollectionsOn(1);
        TestStaticInstances(DataBlock);
        TestMultiple(DataBlock);
        TestInstanceNames(DataBlock);
        TestDeviceNames(DataBlock);
        TestEvents();
        TestDynamicInstances(DataBlock);

        /* Events stay turned on when the driver registers its data blocks again */
        EventObject = OpenListener(Listener);
        CheckEventsOn(1);
        Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_UPDATE_GUIDS);
        ok_eq_hex(Status, STATUS_SUCCESS);
        CheckRequest(WMIUPDATE, FALSE);
        TestDynamicEvent(Listener);
        CheckEventsOn(1);
        CheckCollectionsOn(1);
    }

    Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_DEREGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);

    if (DataBlock)
    {
        CheckNoInstance(DataBlock,
                        &DynamicName,
                        STATUS_WMI_GUID_DISCONNECTED,
                        STATUS_WMI_GUID_DISCONNECTED);
    }

    /* Queries need a provider, events don't */
    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_QUERY, &Object);
    ok_eq_hex(Status, STATUS_WMI_GUID_NOT_FOUND);
    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_NOTIFICATION, &Object);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
        ObDereferenceObject(Object);

    /* A provider that comes later learns who already uses its data block */
    if (EventObject)
    {
        EventsOn = 0;
        CollectionsOn = 0;
        Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_REGISTER);
        ok_eq_hex(Status, STATUS_SUCCESS);
        CheckRequest(WMIREGISTER, FALSE);
        TestDynamicEvent(Listener);
        CheckEventsOn(1);
        CheckCollectionsOn(1);
        ObDereferenceObject(EventObject);
        CheckEventsOn(0);
        ObDereferenceObject(DataBlock);
        CheckCollectionsOn(0);

        Status = IoWMIRegistrationControl(DeviceObject, WMIREG_ACTION_DEREGISTER);
        ok_eq_hex(Status, STATUS_SUCCESS);
    }

    ExFreePoolWithTag(Listener, 'WtmK');
    KmtDriverObject->MajorFunction[IRP_MJ_SYSTEM_CONTROL] = OldDispatch;
}

/* Counted strings, in the way that drivers report them and events return them */
typedef struct _TEST_MOF_NAMES
{
    USHORT PathSize;
    WCHAR Path[sizeof("\\Test\\KmtMof")];
    USHORT NameSize;
    WCHAR Name[sizeof("MofName")];
} TEST_MOF_NAMES, *PTEST_MOF_NAMES;

static const TEST_MOF_NAMES TestMofNames =
{
    sizeof(TestMofNames.Path), L"\\Test\\KmtMof",
    sizeof(TestMofNames.Name), L"MofName"
};
static BOOLEAN CallbackHasMof;

/* A provider without a device, the kernel calls this function instead */
static
NTSTATUS
NTAPI
TestProviderCallback(
    _In_ UCHAR MinorFunction,
    _In_opt_ PVOID DataPath,
    _In_ ULONG BufferSize,
    _Inout_updates_bytes_(BufferSize) PVOID Buffer,
    _In_ PVOID Context,
    _Out_ PULONG ReturnSize)
{
    PWMIREGINFOW RegInfo = Buffer;
    PWNODE_ALL_DATA Node = Buffer;
    ULONG Size;

    ok_irql(PASSIVE_LEVEL);
    ok_eq_pointer(Context, (PVOID)(ULONG_PTR)TestProviderCallback);
    CallbackRequests++;

    if (!NT_SUCCESS(CallbackStatus))
        return CallbackStatus;

    if (MinorFunction == IRP_MN_REGINFO_EX)
    {
        Size = FIELD_OFFSET(WMIREGINFOW, WmiRegGuid[1]) + sizeof(TestMofNames);
        ok(BufferSize >= Size, "BufferSize = %lu\n", BufferSize);
        RtlZeroMemory(RegInfo, Size);
        RegInfo->BufferSize = Size;
        RegInfo->GuidCount = 1;
        RegInfo->WmiRegGuid[0].Guid = CallbackGuid;
        RegInfo->WmiRegGuid[0].Flags = CallbackFlags;
        RegInfo->WmiRegGuid[0].InstanceCount = 1;
        if (CallbackHasMof)
        {
            RegInfo->RegistryPath = FIELD_OFFSET(WMIREGINFOW, WmiRegGuid[1]);
            RegInfo->MofResourceName = RegInfo->RegistryPath +
                                       FIELD_OFFSET(TEST_MOF_NAMES, NameSize);
            RtlCopyMemory((PUCHAR)RegInfo + RegInfo->RegistryPath,
                          &TestMofNames,
                          sizeof(TestMofNames));
        }
        *ReturnSize = Size;
        return STATUS_SUCCESS;
    }

    if ((MinorFunction == IRP_MN_QUERY_ALL_DATA) && IsEqualGUID(DataPath, &CallbackGuid))
    {
        Size = sizeof(*Node) + sizeof(ULONG);
        if (BufferSize < Size)
        {
            Node->WnodeHeader.BufferSize = sizeof(WNODE_TOO_SMALL);
            Node->WnodeHeader.Flags |= WNODE_FLAG_TOO_SMALL;
            ((PWNODE_TOO_SMALL)Node)->SizeNeeded = Size;
            *ReturnSize = sizeof(WNODE_TOO_SMALL);
            return STATUS_SUCCESS;
        }

        Node->WnodeHeader.BufferSize = Size;
        Node->WnodeHeader.Flags |= WNODE_FLAG_FIXED_INSTANCE_SIZE;
        Node->DataBlockOffset = sizeof(*Node);
        Node->InstanceCount = 1;
        Node->FixedInstanceSize = sizeof(ULONG);
        *(PULONG)(Node + 1) = 0xca11bac;
        *ReturnSize = Size;
        return STATUS_SUCCESS;
    }

    return STATUS_INVALID_DEVICE_REQUEST;
}

static
VOID
TestCallbackProvider(VOID)
{
    PDEVICE_OBJECT Provider = (PDEVICE_OBJECT)(ULONG_PTR)TestProviderCallback;
    ULONG64 Buffer[32];
    PWNODE_ALL_DATA Node = (PWNODE_ALL_DATA)Buffer;
    ULONG Size = sizeof(Buffer);
    PVOID DataBlock;
    NTSTATUS Status;

    /* The answer comes before the registration returns, and an error undoes it */
    CallbackFlags = 0;
    CallbackRequests = 0;
    CallbackStatus = STATUS_DEVICE_NOT_READY;
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_REGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_DEVICE_NOT_READY);
    ok_eq_ulong(CallbackRequests, 2UL);
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_DEREGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_INVALID_PARAMETER);

    CallbackRequests = 0;
    CallbackStatus = STATUS_SUCCESS;
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_REGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(CallbackRequests, 1UL);
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_REGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_OBJECT_NAME_EXISTS);
    ok_eq_ulong(CallbackRequests, 1UL);

    Status = IoWMIOpenBlock(&CallbackGuid, WMIGUID_QUERY, &DataBlock);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
    {
        Status = IoWMIQueryAllData(DataBlock, &Size, Buffer);
        ok_eq_hex(Status, STATUS_SUCCESS);
        if (NT_SUCCESS(Status))
        {
            ok(IsEqualGUID(&Node->WnodeHeader.Guid, &CallbackGuid), "Wrong GUID\n");
            ok_eq_ulong(Node->InstanceCount, 1UL);
            ok_eq_hex(*(PULONG)((PUCHAR)Node + Node->DataBlockOffset), 0xca11bacUL);
        }
        ObDereferenceObject(DataBlock);
    }

    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_DEREGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = IoWMIOpenBlock(&CallbackGuid, WMIGUID_QUERY, &DataBlock);
    ok_eq_hex(Status, STATUS_WMI_GUID_NOT_FOUND);
}

/* Drivers in the background may raise the same event, so skip theirs */
static
VOID
CheckChange(
    _Inout_ PTEST_LISTENER Listener,
    _In_ ULONG Expected)
{
    PWNODE_SINGLE_INSTANCE Event = (PWNODE_SINGLE_INSTANCE)Listener->Buffer;
    PULONG Data;
    ULONG i;

    for (i = 0; i < 10; i++)
    {
        if (!WaitForListener(Listener, 5000))
            break;

        Data = (PULONG)((PUCHAR)Event + Event->DataBlockOffset);
        if (!IsEqualGUID((LPGUID)&Data[2], &CallbackGuid))
            continue;

        ok_eq_ulong(Data[0], Expected);
        ok_eq_ulong(Data[1], 1UL);
        ok_eq_ulong(Event->SizeDataBlock, (ULONG)(2 * sizeof(ULONG) + sizeof(GUID)));
        ok_eq_hex(Event->WnodeHeader.Flags, WNODE_FLAG_SINGLE_INSTANCE | WNODE_FLAG_EVENT_ITEM);
        ok_eq_ulong(Event->OffsetInstanceName, 64UL);
        ok_eq_ulong(Event->DataBlockOffset, 96UL);
        CheckEventName(Listener, Event->OffsetInstanceName, L"REGUPDATEINFO");
        return;
    }

    ok(FALSE, "No event for change %lu\n", Expected);
}

static
VOID
TestChangeEvents(VOID)
{
    static const GUID ChangeGuid =
        { 0xb48d49a1, 0xe777, 0x11d0, { 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
    PDEVICE_OBJECT Provider = (PDEVICE_OBJECT)(ULONG_PTR)TestProviderCallback;
    PTEST_LISTENER Listener;
    PVOID Object;
    NTSTATUS Status;

    Listener = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Listener), 'WtmK');
    if (skip(Listener != NULL, "Out of memory\n"))
        return;

    RtlZeroMemory(Listener, sizeof(*Listener));
    KeInitializeEvent(&Listener->Event, SynchronizationEvent, FALSE);
    Status = IoWMIOpenBlock(&ChangeGuid, WMIGUID_NOTIFICATION, &Object);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (!NT_SUCCESS(Status))
        goto Exit;
    Status = IoWMISetNotificationCallback(Object, TestListenerCallback, Listener);
    ok_eq_hex(Status, STATUS_SUCCESS);

    CallbackStatus = STATUS_SUCCESS;
    CallbackFlags = 0;
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_REGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CheckChange(Listener, 1);

    /* The same data block again is no change */
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_UPDATE_GUIDS | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok(!WaitForListener(Listener, 1000) ||
       !IsEqualGUID((PUCHAR)Listener->Buffer + 96 + 2 * sizeof(ULONG), &CallbackGuid),
       "Unexpected event\n");

    CallbackFlags = WMIREG_FLAG_EXPENSIVE;
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_UPDATE_GUIDS | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CheckChange(Listener, 4);

    CallbackFlags = WMIREG_FLAG_REMOVE_GUID;
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_UPDATE_GUIDS | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CheckChange(Listener, 2);

    CallbackFlags = 0;
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_UPDATE_GUIDS | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CheckChange(Listener, 1);

    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_DEREGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CheckChange(Listener, 2);

    ObDereferenceObject(Object);

Exit:
    ExFreePoolWithTag(Listener, 'WtmK');
}

static
VOID
TestMofEvent(
    _In_ BOOLEAN IsAdded)
{
    static const GUID AddedGuid =
        { 0xb48d49a2, 0xe777, 0x11d0, { 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
    static const GUID RemovedGuid =
        { 0xb48d49a3, 0xe777, 0x11d0, { 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
    PDEVICE_OBJECT Provider = (PDEVICE_OBJECT)(ULONG_PTR)TestProviderCallback;
    PWNODE_SINGLE_INSTANCE Event;
    PTEST_LISTENER Listener;
    PVOID Object;
    NTSTATUS Status;

    Listener = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Listener), 'WtmK');
    if (skip(Listener != NULL, "Out of memory\n"))
        return;

    RtlZeroMemory(Listener, sizeof(*Listener));
    KeInitializeEvent(&Listener->Event, SynchronizationEvent, FALSE);
    Status = IoWMIOpenBlock(IsAdded ? &AddedGuid : &RemovedGuid, WMIGUID_NOTIFICATION, &Object);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (!NT_SUCCESS(Status))
        goto Exit;
    Status = IoWMISetNotificationCallback(Object, TestListenerCallback, Listener);
    ok_eq_hex(Status, STATUS_SUCCESS);

    CallbackStatus = STATUS_SUCCESS;
    CallbackFlags = 0;
    CallbackHasMof = TRUE;
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_REGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    Status = IoWMIRegistrationControl(Provider, WMIREG_ACTION_DEREGISTER | 0x80000000);
    ok_eq_hex(Status, STATUS_SUCCESS);
    CallbackHasMof = FALSE;

    if (!skip(WaitForListener(Listener, 5000), "No event\n"))
    {
        Event = (PWNODE_SINGLE_INSTANCE)Listener->Buffer;
        ok_eq_ulong(Event->WnodeHeader.ProviderId, 1UL);
        ok_eq_hex(Event->WnodeHeader.Flags,
                  WNODE_FLAG_SINGLE_INSTANCE | WNODE_FLAG_EVENT_ITEM | WNODE_FLAG_INTERNAL);
        ok_eq_ulong(Event->OffsetInstanceName, 64UL);
        ok_eq_ulong(Event->DataBlockOffset, 72UL);
        ok_eq_ulong(Event->SizeDataBlock, (ULONG)sizeof(TestMofNames));
        ok(RtlCompareMemory((PUCHAR)Event + 72, &TestMofNames, sizeof(TestMofNames)) ==
           sizeof(TestMofNames), "Wrong names\n");
    }

    ObDereferenceObject(Object);

Exit:
    ExFreePoolWithTag(Listener, 'WtmK');
}

/* The null GUID can have a default, but a data block may also have its own descriptor */
static
VOID
TestSecurity(VOID)
{
    static const WCHAR ValueName[] = L"3b0d1c52-7e44-4f19-9a26-51c80e7d43b2";
    SECURITY_DESCRIPTOR Descriptor;
    PSECURITY_DESCRIPTOR ObjectDescriptor;
    BOOLEAN IsAllocated, IsPresent, IsDefaulted;
    HANDLE Handle = NULL;
    PVOID Object;
    PACL Dacl;
    NTSTATUS Status;

    RtlDeleteRegistryValue(RTL_REGISTRY_CONTROL, L"WMI\\Security", ValueName);

    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_NOTIFICATION, &Object);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (!NT_SUCCESS(Status))
        return;

    /* System, users, administrators and both services */
    Dacl = NULL;
    Status = ObGetObjectSecurity(Object, &ObjectDescriptor, &IsAllocated);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
    {
        Status = RtlGetDaclSecurityDescriptor(ObjectDescriptor, &IsPresent, &Dacl, &IsDefaulted);
        ok_eq_hex(Status, STATUS_SUCCESS);
        ok(IsPresent && Dacl, "No DACL\n");
        if (Dacl)
            ok_eq_uint(Dacl->AceCount, 5);
        ObReleaseObjectSecurity(ObjectDescriptor, IsAllocated);
    }

    /* A new descriptor is kept for objects that are opened later */
    Status = ObOpenObjectByPointer(Object,
                                   OBJ_KERNEL_HANDLE,
                                   NULL,
                                   WRITE_DAC,
                                   NULL,
                                   KernelMode,
                                   &Handle);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
    {
        RtlCreateSecurityDescriptor(&Descriptor, SECURITY_DESCRIPTOR_REVISION);
        RtlSetDaclSecurityDescriptor(&Descriptor, TRUE, NULL, FALSE);
        Status = ZwSetSecurityObject(Handle, DACL_SECURITY_INFORMATION, &Descriptor);
        ok_eq_hex(Status, STATUS_SUCCESS);
        ZwClose(Handle);
    }
    ObDereferenceObject(Object);

    Status = IoWMIOpenBlock(&TestGuid, WMIGUID_NOTIFICATION, &Object);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
    {
        Status = ObGetObjectSecurity(Object, &ObjectDescriptor, &IsAllocated);
        ok_eq_hex(Status, STATUS_SUCCESS);
        if (NT_SUCCESS(Status))
        {
            Dacl = (PACL)-1;
            RtlGetDaclSecurityDescriptor(ObjectDescriptor, &IsPresent, &Dacl, &IsDefaulted);
            ok(IsPresent, "No DACL\n");
            ok_eq_pointer(Dacl, NULL);
            ObReleaseObjectSecurity(ObjectDescriptor, IsAllocated);
        }
        ObDereferenceObject(Object);
    }

    Status = RtlDeleteRegistryValue(RTL_REGISTRY_CONTROL, L"WMI\\Security", ValueName);
    ok_eq_hex(Status, STATUS_SUCCESS);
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
    TestCallbackProvider();
    TestChangeEvents();
    TestMofEvent(TRUE);
    TestMofEvent(FALSE);
    TestSecurity();

    IoDeleteDevice(DeviceObject);
}

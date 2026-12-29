/*
 * PROJECT:     ReactOS kernel-mode tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     WMI provider for the user mode test
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <kmt_test.h>
#include <wmistr.h>
#define _WMIKM_
#include <evntrace.h>
#include "IoWmiUser.h"

/* The headers only have it for WPP */
NTSTATUS
__cdecl
WmiTraceMessage(
    _In_ TRACEHANDLE LoggerHandle,
    _In_ ULONG MessageFlags,
    _In_ LPGUID MessageGuid,
    _In_ USHORT MessageNumber,
    ...);

#define TEST_POOL_TAG 'UmtK'

static KMT_IRP_HANDLER TestSystemControl;
static KMT_MESSAGE_HANDLER TestMessageHandler;

static PDEVICE_OBJECT ProviderDevice;
static UNICODE_STRING DriverPath;
static ULONG InstanceValues[TEST_INSTANCES];
static TEST_COUNTS Counts;

NTSTATUS
TestEntry(
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PCUNICODE_STRING RegistryPath,
    _Out_ PCWSTR *DeviceName,
    _Inout_ INT *Flags)
{
    NTSTATUS Status;
    ULONG i;

    PAGED_CODE();

    DriverPath.Buffer = ExAllocatePoolWithTag(NonPagedPool, RegistryPath->Length, TEST_POOL_TAG);
    if (!DriverPath.Buffer)
        return STATUS_INSUFFICIENT_RESOURCES;
    DriverPath.MaximumLength = RegistryPath->Length;
    RtlCopyUnicodeString(&DriverPath, RegistryPath);

    *DeviceName = L"IoWmiUser";
    *Flags = TESTENTRY_NO_EXCLUSIVE_DEVICE;

    for (i = 0; i < TEST_INSTANCES; i++)
        InstanceValues[i] = TEST_VALUE(i);

    KmtRegisterIrpHandler(IRP_MJ_SYSTEM_CONTROL, NULL, TestSystemControl);
    KmtRegisterMessageHandler(0, NULL, TestMessageHandler);

    Status = IoCreateDevice(DriverObject,
                            0,
                            NULL,
                            FILE_DEVICE_UNKNOWN,
                            0,
                            FALSE,
                            &ProviderDevice);
    ok_eq_hex(Status, STATUS_SUCCESS);
    if (!NT_SUCCESS(Status))
        return Status;

    ProviderDevice->Flags &= ~DO_DEVICE_INITIALIZING;
    Status = IoWMIRegistrationControl(ProviderDevice, WMIREG_ACTION_REGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);

    return STATUS_SUCCESS;
}

VOID
TestUnload(
    _In_ PDRIVER_OBJECT DriverObject)
{
    NTSTATUS Status;

    PAGED_CODE();

    UNREFERENCED_PARAMETER(DriverObject);

    Status = IoWMIRegistrationControl(ProviderDevice, WMIREG_ACTION_DEREGISTER);
    ok_eq_hex(Status, STATUS_SUCCESS);
    IoDeleteDevice(ProviderDevice);
    ExFreePoolWithTag(DriverPath.Buffer, TEST_POOL_TAG);
}

static
ULONG_PTR
SetTooSmall(
    _Out_ PWNODE_TOO_SMALL TooSmall,
    _In_ ULONG SizeNeeded)
{
    TooSmall->WnodeHeader.BufferSize = sizeof(*TooSmall);
    TooSmall->WnodeHeader.Flags |= WNODE_FLAG_TOO_SMALL;
    TooSmall->SizeNeeded = SizeNeeded;
    return sizeof(*TooSmall);
}

static
ULONG_PTR
FillRegInfo(
    _Out_ PWMIREGINFOW RegInfo,
    _In_ ULONG BufferSize)
{
    static const WCHAR BaseName[] = TEST_BASE_NAME;
    static const WCHAR MofName[] = TEST_MOF_NAME;
    const USHORT NameLength = sizeof(BaseName) - sizeof(UNICODE_NULL);
    ULONG NameOffset = FIELD_OFFSET(WMIREGINFOW, WmiRegGuid[2]);
    ULONG MofOffset = NameOffset + sizeof(USHORT) + NameLength;
    ULONG PathOffset = MofOffset + sizeof(USHORT) + sizeof(MofName);
    ULONG Size = PathOffset + sizeof(USHORT) + DriverPath.Length;
    PUSHORT Name;
    ULONG i;

    if (BufferSize < Size)
    {
        RegInfo->BufferSize = Size;
        return sizeof(ULONG);
    }

    RtlZeroMemory(RegInfo, Size);
    RegInfo->BufferSize = Size;
    RegInfo->GuidCount = 2;
    RegInfo->WmiRegGuid[0].Guid = TestDataGuid;
    RegInfo->WmiRegGuid[0].Flags = WMIREG_FLAG_EXPENSIVE;
    RegInfo->WmiRegGuid[1].Guid = TestEventGuid;
    RegInfo->WmiRegGuid[1].Flags = WMIREG_FLAG_EVENT_ONLY_GUID;
    for (i = 0; i < 2; i++)
    {
        RegInfo->WmiRegGuid[i].Flags |= WMIREG_FLAG_INSTANCE_BASENAME;
        RegInfo->WmiRegGuid[i].InstanceCount = TEST_INSTANCES;
        RegInfo->WmiRegGuid[i].BaseNameOffset = NameOffset;
    }

    Name = (PUSHORT)((PUCHAR)RegInfo + NameOffset);
    *Name = NameLength;
    RtlCopyMemory(Name + 1, BaseName, NameLength);

    /* The length may include the terminator */
    RegInfo->MofResourceName = MofOffset;
    Name = (PUSHORT)((PUCHAR)RegInfo + MofOffset);
    *Name = sizeof(MofName);
    RtlCopyMemory(Name + 1, MofName, sizeof(MofName));

    RegInfo->RegistryPath = PathOffset;
    Name = (PUSHORT)((PUCHAR)RegInfo + PathOffset);
    *Name = DriverPath.Length;
    RtlCopyMemory(Name + 1, DriverPath.Buffer, DriverPath.Length);
    return Size;
}

static
NTSTATUS
QueryAllData(
    _Inout_ PWNODE_ALL_DATA AllData,
    _In_ ULONG BufferSize,
    _Out_ PULONG_PTR Information)
{
    ULONG Size = sizeof(*AllData) + sizeof(InstanceValues);

    Counts.Queries++;
    if (BufferSize < Size)
    {
        *Information = SetTooSmall((PWNODE_TOO_SMALL)AllData, Size);
        return STATUS_SUCCESS;
    }

    AllData->WnodeHeader.BufferSize = Size;
    AllData->WnodeHeader.Flags |= WNODE_FLAG_FIXED_INSTANCE_SIZE;
    AllData->DataBlockOffset = sizeof(*AllData);
    AllData->InstanceCount = TEST_INSTANCES;
    AllData->FixedInstanceSize = sizeof(InstanceValues[0]);
    RtlCopyMemory(AllData + 1, InstanceValues, sizeof(InstanceValues));
    *Information = Size;
    return STATUS_SUCCESS;
}

static
NTSTATUS
QueryInstance(
    _Inout_ PWNODE_SINGLE_INSTANCE Instance,
    _In_ ULONG BufferSize,
    _Out_ PULONG_PTR Information)
{
    ULONG Size = Instance->DataBlockOffset + sizeof(InstanceValues[0]);

    Counts.Queries++;
    if (BufferSize < Size)
    {
        *Information = SetTooSmall((PWNODE_TOO_SMALL)Instance, Size);
        return STATUS_SUCCESS;
    }

    Instance->WnodeHeader.BufferSize = Size;
    Instance->SizeDataBlock = sizeof(InstanceValues[0]);
    *(PULONG)((PUCHAR)Instance + Instance->DataBlockOffset) =
        InstanceValues[Instance->InstanceIndex];
    *Information = Size;
    return STATUS_SUCCESS;
}

static
NTSTATUS
RunMethod(
    _Inout_ PWNODE_METHOD_ITEM Method,
    _In_ ULONG BufferSize,
    _Out_ PULONG_PTR Information)
{
    PUCHAR Data = (PUCHAR)Method + Method->DataBlockOffset;
    ULONG InputSize = Method->SizeDataBlock;
    ULONG Size = Method->DataBlockOffset + sizeof(ULONG) + InputSize;
    ULONG Sum = 0, i;

    if (Method->MethodId == TEST_METHOD_FAIL)
        return STATUS_DEVICE_BUSY;
    if (Method->MethodId != TEST_METHOD_SUM)
        return STATUS_WMI_ITEMID_NOT_FOUND;

    if (BufferSize < Size)
    {
        *Information = SetTooSmall((PWNODE_TOO_SMALL)Method, Size);
        return STATUS_SUCCESS;
    }

    for (i = 0; i < InputSize; i++)
        Sum += Data[i];

    *(PULONG)Data = Sum;
    RtlFillMemory(Data + sizeof(ULONG), InputSize, (UCHAR)Sum);
    Method->SizeDataBlock = sizeof(ULONG) + InputSize;
    Method->WnodeHeader.BufferSize = Size;
    *Information = Size;
    return STATUS_SUCCESS;
}

static
NTSTATUS
TestSystemControl(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_ PIRP Irp,
    _In_ PIO_STACK_LOCATION IoStackLocation)
{
    PVOID Buffer = IoStackLocation->Parameters.WMI.Buffer;
    ULONG BufferSize = IoStackLocation->Parameters.WMI.BufferSize;
    PWNODE_SINGLE_INSTANCE Instance = Buffer;
    PWNODE_SINGLE_ITEM Item = Buffer;
    NTSTATUS Status = Irp->IoStatus.Status;
    ULONG_PTR Information = 0;
    BOOLEAN IsData = FALSE;

    if (DeviceObject == ProviderDevice)
    {
        if ((IoStackLocation->MinorFunction != IRP_MN_REGINFO) &&
            (IoStackLocation->MinorFunction != IRP_MN_REGINFO_EX))
        {
            IsData = RtlCompareMemory(IoStackLocation->Parameters.WMI.DataPath,
                                      &TestDataGuid,
                                      sizeof(TestDataGuid)) == sizeof(TestDataGuid);
        }

        switch (IoStackLocation->MinorFunction)
        {
            case IRP_MN_REGINFO:
            case IRP_MN_REGINFO_EX:
                Information = FillRegInfo(Buffer, BufferSize);
                Status = STATUS_SUCCESS;
                if (Information == sizeof(ULONG))
                    Status = STATUS_BUFFER_TOO_SMALL;
                break;

            case IRP_MN_QUERY_ALL_DATA:
                ok(IsData, "Query for the wrong data block\n");
                ok_eq_long(Counts.CollectionsOn, 1L);
                Status = QueryAllData(Buffer, BufferSize, &Information);
                break;

            case IRP_MN_QUERY_SINGLE_INSTANCE:
                ok(IsData, "Query for the wrong data block\n");
                ok(Instance->InstanceIndex < TEST_INSTANCES, "Bad index\n");
                Status = QueryInstance(Buffer, BufferSize, &Information);
                break;

            case IRP_MN_CHANGE_SINGLE_INSTANCE:
                Counts.Changes++;
                ok(IsData, "Change of the wrong data block\n");
                ok(Instance->InstanceIndex < TEST_INSTANCES, "Bad index\n");
                ok_eq_ulong(Instance->WnodeHeader.Version, (ULONG)TEST_VERSION);
                Status = STATUS_WMI_SET_FAILURE;
                if (Instance->SizeDataBlock == sizeof(ULONG))
                {
                    InstanceValues[Instance->InstanceIndex] =
                        *(PULONG)((PUCHAR)Instance + Instance->DataBlockOffset);
                    Status = STATUS_SUCCESS;
                }
                break;

            case IRP_MN_CHANGE_SINGLE_ITEM:
                Counts.Changes++;
                ok(IsData, "Change of the wrong data block\n");
                ok(Item->InstanceIndex < TEST_INSTANCES, "Bad index\n");
                Status = STATUS_WMI_READ_ONLY;
                if ((Item->ItemId == TEST_ITEM_ID) && (Item->SizeDataItem == sizeof(ULONG)))
                {
                    InstanceValues[Item->InstanceIndex] =
                        *(PULONG)((PUCHAR)Item + Item->DataBlockOffset);
                    Status = STATUS_SUCCESS;
                }
                break;

            case IRP_MN_EXECUTE_METHOD:
                ok(IsData, "Method of the wrong data block\n");
                Status = RunMethod(Buffer, BufferSize, &Information);
                break;

            case IRP_MN_ENABLE_COLLECTION:
                ok(IsData, "Collection for the wrong data block\n");
                InterlockedIncrement(&Counts.CollectionsOn);
                Status = STATUS_SUCCESS;
                break;

            case IRP_MN_DISABLE_COLLECTION:
                ok(IsData, "Collection for the wrong data block\n");
                InterlockedDecrement(&Counts.CollectionsOn);
                Status = STATUS_SUCCESS;
                break;

            case IRP_MN_ENABLE_EVENTS:
                InterlockedIncrement(&Counts.EventsOn);
                Status = STATUS_SUCCESS;
                break;

            case IRP_MN_DISABLE_EVENTS:
                InterlockedDecrement(&Counts.EventsOn);
                Status = STATUS_SUCCESS;
                break;
        }
    }

    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Information;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

/* The kernel frees the event, but only if it takes it */
static
NTSTATUS
WriteEvent(
    _In_ PWNODE_HEADER Wnode,
    _In_ ULONG Flags)
{
    NTSTATUS Status;

    Wnode->ProviderId = IoWMIDeviceObjectToProviderId(ProviderDevice);
    Wnode->Guid = TestEventGuid;
    Wnode->Flags = WNODE_FLAG_STATIC_INSTANCE_NAMES | Flags;
    KeQuerySystemTime(&Wnode->TimeStamp);

    Status = IoWMIWriteEvent(Wnode);
    if (!NT_SUCCESS(Status))
        ExFreePoolWithTag(Wnode, TEST_POOL_TAG);

    return Status;
}

static
NTSTATUS
WriteEvents(
    _In_ PTEST_WRITE_EVENTS Write)
{
    ULONG DataOffset = ALIGN_UP_BY(FIELD_OFFSET(WNODE_SINGLE_INSTANCE, VariableData), 8);
    ULONG Size = DataOffset + Write->DataSize;
    PWNODE_SINGLE_INSTANCE Instance;
    NTSTATUS Status = STATUS_SUCCESS;
    ULONG i;

    if ((Write->DataSize < sizeof(ULONG)) || (Write->DataSize > 0x100000))
        return STATUS_INVALID_PARAMETER;

    for (i = 0; (i < Write->Count) && NT_SUCCESS(Status); i++)
    {
        Instance = ExAllocatePoolWithTag(NonPagedPool, Size, TEST_POOL_TAG);
        if (!Instance)
            return STATUS_INSUFFICIENT_RESOURCES;

        RtlZeroMemory(Instance, Size);
        Instance->WnodeHeader.BufferSize = Size;
        Instance->WnodeHeader.Version = 1;
        Instance->InstanceIndex = Write->InstanceIndex;
        Instance->DataBlockOffset = DataOffset;
        Instance->SizeDataBlock = Write->DataSize;
        *(PULONG)((PUCHAR)Instance + DataOffset) = Write->FirstValue + i;
        Status = WriteEvent(&Instance->WnodeHeader,
                            WNODE_FLAG_SINGLE_INSTANCE | WNODE_FLAG_EVENT_ITEM);
    }

    return Status;
}

static
NTSTATUS
WriteReference(
    _In_ ULONG InstanceIndex)
{
    PWNODE_EVENT_REFERENCE Reference;

    Reference = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Reference), TEST_POOL_TAG);
    if (!Reference)
        return STATUS_INSUFFICIENT_RESOURCES;

    RtlZeroMemory(Reference, sizeof(*Reference));
    Reference->WnodeHeader.BufferSize = sizeof(*Reference);
    Reference->TargetGuid = TestDataGuid;
    Reference->TargetDataBlockSize = sizeof(ULONG);
    Reference->TargetInstanceIndex = InstanceIndex;
    return WriteEvent(&Reference->WnodeHeader, WNODE_FLAG_EVENT_REFERENCE);
}

static KSTART_ROUTINE FindSession;

/* Runs in a system thread, the names have to come from the previous mode */
static
VOID
NTAPI
FindSession(
    _In_ PVOID Context)
{
    UNICODE_STRING SessionName = RTL_CONSTANT_STRING(TEST_SESSION_NAME);
    UNICODE_STRING OtherName = RTL_CONSTANT_STRING(L"There is no such session");
    PTRACEHANDLE TraceHandle = Context;
    TRACEHANDLE Handle = 0;
    ULONG Length = 0;
    NTSTATUS Status;

    Status = WmiQueryTraceInformation(TraceHandleByNameClass,
                                      &Handle,
                                      sizeof(Handle),
                                      &Length,
                                      &SessionName);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(Length, (ULONG)sizeof(Handle));
    ok_eq_uint((USHORT)Handle, (USHORT)*TraceHandle);

    Status = WmiQueryTraceInformation(TraceHandleByNameClass,
                                      &Handle,
                                      sizeof(Handle),
                                      NULL,
                                      &OtherName);
    ok_eq_hex(Status, STATUS_WMI_INSTANCE_NOT_FOUND);
}

/* Writes an event and a message to the trace session */
static
NTSTATUS
WriteTrace(
    _In_ TRACEHANDLE TraceHandle)
{
    UNICODE_STRING SessionName = RTL_CONSTANT_STRING(TEST_SESSION_NAME);
    ULONG Value, Data = TEST_TRACE_DATA;
    TRACEHANDLE Handle;
    NTSTATUS Status;
    PKTHREAD Thread;
    struct
    {
        EVENT_TRACE_HEADER Header;
        ULONG Data[2];
    } Event;

    Thread = KmtStartThread(FindSession, &TraceHandle);
    KmtFinishThread(Thread, NULL);

    /* The caller is an application */
    Status = WmiQueryTraceInformation(TraceHandleByNameClass,
                                      &Handle,
                                      sizeof(Handle),
                                      NULL,
                                      &SessionName);
    ok_eq_hex(Status, STATUS_ACCESS_VIOLATION);

    Value = 1;
    Status = WmiQueryTraceInformation(LoggerEventsLostClass,
                                      &Value,
                                      sizeof(Value),
                                      NULL,
                                      &TraceHandle);
    ok_eq_hex(Status, STATUS_SUCCESS);
    ok_eq_ulong(Value, 0UL);

    Status = WmiQueryTraceInformation(LoggerEventsLostClass, &Value, 1, NULL, &TraceHandle);
    ok_eq_hex(Status, STATUS_INFO_LENGTH_MISMATCH);

    /* The session copies the event, so it doesn't have to come from pool */
    RtlZeroMemory(&Event, sizeof(Event));
    ((PWNODE_HEADER)&Event)->BufferSize = sizeof(Event);
    ((PWNODE_HEADER)&Event)->HistoricalContext = TraceHandle;
    Event.Header.Guid = TestTraceGuid;
    Event.Header.Flags = WNODE_FLAG_TRACED_GUID;
    Event.Data[0] = TEST_TRACE_DATA;
    Status = IoWMIWriteEvent(&Event);
    ok_eq_hex(Status, STATUS_SUCCESS);

    return WmiTraceMessage(TraceHandle,
                           TRACE_MESSAGE_GUID | TRACE_MESSAGE_TIMESTAMP,
                           (LPGUID)&TestMessageGuid,
                           1,
                           &Data,
                           sizeof(Data),
                           NULL);
}

static
NTSTATUS
TestMessageHandler(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_ ULONG ControlCode,
    _In_opt_ PVOID Buffer,
    _In_ SIZE_T InLength,
    _Inout_ PSIZE_T OutLength)
{
    SIZE_T OutputSize = *OutLength;

    UNREFERENCED_PARAMETER(DeviceObject);

    *OutLength = 0;
    switch (ControlCode)
    {
        case IOCTL_WRITE_EVENTS:
            if (InLength != sizeof(TEST_WRITE_EVENTS))
                return STATUS_INVALID_BUFFER_SIZE;
            return WriteEvents(Buffer);

        case IOCTL_WRITE_REFERENCE:
            if (InLength != sizeof(ULONG))
                return STATUS_INVALID_BUFFER_SIZE;
            return WriteReference(*(PULONG)Buffer);

        case IOCTL_WRITE_TRACE:
            if (InLength != sizeof(TRACEHANDLE))
                return STATUS_INVALID_BUFFER_SIZE;
            return WriteTrace(*(PTRACEHANDLE)Buffer);

        case IOCTL_GET_COUNTS:
            if (OutputSize < sizeof(Counts))
                return STATUS_INVALID_BUFFER_SIZE;
            RtlCopyMemory(Buffer, &Counts, sizeof(Counts));
            *OutLength = sizeof(Counts);
            return STATUS_SUCCESS;
    }

    return STATUS_NOT_SUPPORTED;
}

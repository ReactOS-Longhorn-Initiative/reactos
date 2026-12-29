/*
 * PROJECT:     ReactOS kernel-mode tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests the WMI functions of advapi32 with a provider that supports everything
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <kmt_test.h>
#include <wmium.h>
#include <evntrace.h>
#include "IoWmiUser.h"

#define TEST_TIMEOUT 10000
#define TEST_MAX_EVENTS 128

typedef struct _TEST_RECEIVER
{
    HANDLE Event;
    LONG Count;
    LONG Expected;
    BOOL IsAnsi;
    BOOL IsRemovedByCallback;
    DWORD ThreadId;
    ULONG Lost;
    ULONG Sizes[TEST_MAX_EVENTS];
    ULONG Values[TEST_MAX_EVENTS];
    GUID Guid;
    WCHAR Name[32];
} TEST_RECEIVER, *PTEST_RECEIVER;

static
VOID
ReadName(
    _In_ PWNODE_HEADER Wnode,
    _In_ ULONG NameOffset,
    _Out_writes_(32) PWSTR Name)
{
    PUSHORT Counted = (PUSHORT)((PUCHAR)Wnode + NameOffset);
    ULONG i, Length = *Counted;

    ZeroMemory(Name, 32 * sizeof(*Name));
    if (Wnode->Flags & WNODE_FLAG_ANSI_INSTANCENAMES)
    {
        for (i = 0; i < min(Length, 31); i++)
            Name[i] = ((PCHAR)(Counted + 1))[i];
    }
    else
    {
        CopyMemory(Name, Counted + 1, min(Length, 31 * sizeof(*Name)));
    }
}

static
VOID
WINAPI
EventCallback(
    PWNODE_HEADER Wnode,
    UINT_PTR Context)
{
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Wnode;
    PTEST_RECEIVER Receiver = (PTEST_RECEIVER)Context;
    ULONG Error;
    LONG i = Receiver->Count;

    ok_eq_ulong(Wnode->Linkage, 0UL);
    ok(!!(Wnode->Flags & WNODE_FLAG_EVENT_ITEM), "No WNODE_FLAG_EVENT_ITEM\n");
    ok(!!(Wnode->Flags & WNODE_FLAG_ANSI_INSTANCENAMES) == Receiver->IsAnsi, "Wrong format\n");

    Receiver->ThreadId = GetCurrentThreadId();
    Receiver->Guid = Wnode->Guid;
    Receiver->Lost += Wnode->Version >> 16;
    if (i < TEST_MAX_EVENTS)
    {
        Receiver->Sizes[i] = Instance->SizeDataBlock;
        Receiver->Values[i] = *(PULONG)((PUCHAR)Wnode + Instance->DataBlockOffset);
    }
    if (Instance->OffsetInstanceName)
        ReadName(Wnode, Instance->OffsetInstanceName, Receiver->Name);

    if (Receiver->IsRemovedByCallback)
    {
        Error = WmiNotificationRegistrationW((LPGUID)&TestEventGuid, FALSE, EventCallback, 0, 0);
        ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    }

    if (InterlockedIncrement(&Receiver->Count) == Receiver->Expected)
        SetEvent(Receiver->Event);
}

/* The same callback can't be registered twice, so there is one more */
static
VOID
WINAPI
OtherEventCallback(
    PWNODE_HEADER Wnode,
    UINT_PTR Context)
{
    EventCallback(Wnode, Context);
}

static
VOID
ResetReceiver(
    _Inout_ PTEST_RECEIVER Receiver,
    _In_ LONG Expected)
{
    HANDLE Event = Receiver->Event;
    BOOL IsAnsi = Receiver->IsAnsi;

    ZeroMemory(Receiver, sizeof(*Receiver));
    ResetEvent(Event);
    Receiver->Event = Event;
    Receiver->IsAnsi = IsAnsi;
    Receiver->Expected = Expected;
}

static
VOID
CheckReceiver(
    _In_ PTEST_RECEIVER Receiver,
    _In_ PCWSTR Name,
    _In_ ULONG FirstValue)
{
    LONG i;

    ok_eq_ulong(WaitForSingleObject(Receiver->Event, TEST_TIMEOUT), (ULONG)WAIT_OBJECT_0);
    ok_eq_long(Receiver->Count, Receiver->Expected);
    ok_eq_ulong(Receiver->Lost, 0UL);
    ok_eq_wstr(Receiver->Name, Name);
    for (i = 0; i < min(Receiver->Count, Receiver->Expected); i++)
        ok_eq_ulong(Receiver->Values[i], FirstValue + i);
}

static
VOID
WriteEvents(
    _In_ ULONG Count,
    _In_ ULONG InstanceIndex,
    _In_ ULONG FirstValue,
    _In_ ULONG DataSize)
{
    TEST_WRITE_EVENTS Write = { Count, InstanceIndex, FirstValue, DataSize };
    DWORD Length = 0;
    DWORD Error;

    Error = KmtSendBufferToDriver(IOCTL_WRITE_EVENTS, &Write, sizeof(Write), &Length);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
}

static
VOID
GetCounts(
    _Out_ PTEST_COUNTS Counts)
{
    DWORD Length = sizeof(*Counts);
    DWORD Error;

    ZeroMemory(Counts, sizeof(*Counts));
    Error = KmtSendBufferToDriver(IOCTL_GET_COUNTS, Counts, 0, &Length);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
}

/* The last reference to a data block may be dropped a bit later by the kernel */
static
VOID
CheckEventsOn(
    _In_ LONG Expected)
{
    TEST_COUNTS Counts;
    ULONG i;

    for (i = 0; i < 100; i++)
    {
        GetCounts(&Counts);
        if (Counts.EventsOn == Expected)
            break;

        Sleep(50);
    }

    ok_eq_long(Counts.EventsOn, Expected);
}

static
VOID
CheckCollectionsOn(
    _In_ LONG Expected)
{
    TEST_COUNTS Counts;
    ULONG i;

    for (i = 0; i < 100; i++)
    {
        GetCounts(&Counts);
        if (Counts.CollectionsOn == Expected)
            break;

        Sleep(50);
    }

    ok_eq_long(Counts.CollectionsOn, Expected);
}

static
WMIHANDLE
OpenBlock(
    _In_ const GUID *Guid,
    _In_ ULONG DesiredAccess)
{
    WMIHANDLE Handle = NULL;
    ULONG Error, i;

    /* The kernel asks new providers for their data blocks in the background */
    for (i = 0; i < 100; i++)
    {
        Error = WmiOpenBlock((LPGUID)Guid, DesiredAccess, &Handle);
        if (Error != ERROR_WMI_GUID_NOT_FOUND)
            break;

        Sleep(50);
    }

    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    return Handle;
}

static
ULONG
QueryValue(
    _In_ WMIHANDLE Handle,
    _In_ PCWSTR Name)
{
    ULONG64 Buffer[32];
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Buffer;
    ULONG Size = sizeof(Buffer);
    ULONG Error;

    Error = WmiQuerySingleInstanceW(Handle, Name, &Size, Buffer);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return MAXULONG;

    ok_eq_ulong(Instance->SizeDataBlock, (ULONG)sizeof(ULONG));
    return *(PULONG)((PUCHAR)Buffer + Instance->DataBlockOffset);
}

static
VOID
Test_AllData(
    _In_ WMIHANDLE Handle)
{
    ULONG64 Buffer[64];
    PWNODE_ALL_DATA AllData = (PWNODE_ALL_DATA)Buffer;
    ULONG Size, Needed = 0, Error, i;
    WCHAR Name[32], Expected[32];
    PULONG NameOffsets;
    BOOL IsAnsi;

    Error = WmiQueryAllDataW(Handle, &Needed, NULL);
    ok_eq_ulong(Error, (ULONG)ERROR_INSUFFICIENT_BUFFER);
    ok(Needed > sizeof(*AllData), "Needed = %lu\n", Needed);
    ok(Needed <= sizeof(Buffer), "Needed = %lu\n", Needed);

    for (IsAnsi = FALSE; IsAnsi <= TRUE; IsAnsi++)
    {
        Size = Needed - 1;
        Error = IsAnsi ? WmiQueryAllDataA(Handle, &Size, Buffer) :
                         WmiQueryAllDataW(Handle, &Size, Buffer);
        ok_eq_ulong(Error, (ULONG)ERROR_INSUFFICIENT_BUFFER);
        ok_eq_ulong(Size, Needed);

        Error = IsAnsi ? WmiQueryAllDataA(Handle, &Size, Buffer) :
                         WmiQueryAllDataW(Handle, &Size, Buffer);
        ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
        if (skip(Error == ERROR_SUCCESS, "No data\n"))
            continue;

        ok_eq_ulong(AllData->InstanceCount, (ULONG)TEST_INSTANCES);
        ok_eq_ulong(AllData->FixedInstanceSize, (ULONG)sizeof(ULONG));
        NameOffsets = (PULONG)((PUCHAR)Buffer + AllData->OffsetInstanceNameOffsets);
        for (i = 0; i < TEST_INSTANCES; i++)
        {
            ok_eq_ulong(((PULONG)((PUCHAR)Buffer + AllData->DataBlockOffset))[i],
                        (ULONG)TEST_VALUE(i));
            _snwprintf(Expected, RTL_NUMBER_OF(Expected), L"%s%lu", TEST_BASE_NAME, i);
            ReadName(&AllData->WnodeHeader, NameOffsets[i], Name);
            ok_eq_wstr(Name, Expected);
        }
    }
}

static
VOID
Test_Changes(
    _In_ WMIHANDLE Handle)
{
    ULONG64 Buffer[32];
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Buffer;
    ULONG Value, Size, Error;
    WCHAR Name[32];

    ok_eq_ulong(QueryValue(Handle, TEST_BASE_NAME L"1"), (ULONG)TEST_VALUE(1));
    ok_eq_ulong(QueryValue(Handle, L"KMTWMIUSER2"), (ULONG)TEST_VALUE(2));

    Size = sizeof(Buffer);
    Error = WmiQuerySingleInstanceA(Handle, "KmtWmiUser0", &Size, Buffer);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    if (Error == ERROR_SUCCESS)
    {
        ok(!!(Instance->WnodeHeader.Flags & WNODE_FLAG_ANSI_INSTANCENAMES), "Not ANSI\n");
        ReadName(&Instance->WnodeHeader, Instance->OffsetInstanceName, Name);
        ok_eq_wstr(Name, TEST_BASE_NAME L"0");
    }

    /* Every function has to change the right instance and nothing else */
    Value = 1000;
    Error = WmiSetSingleInstanceW(Handle, TEST_BASE_NAME L"1", TEST_VERSION, sizeof(Value), &Value);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_ulong(QueryValue(Handle, TEST_BASE_NAME L"1"), 1000UL);
    Value = 1001;
    Error = WmiSetSingleInstanceA(Handle, "KmtWmiUser1", TEST_VERSION, sizeof(Value), &Value);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_ulong(QueryValue(Handle, TEST_BASE_NAME L"1"), 1001UL);
    Value = 1002;
    Error = WmiSetSingleItemW(Handle,
                              TEST_BASE_NAME L"1",
                              TEST_ITEM_ID,
                              TEST_VERSION,
                              sizeof(Value),
                              &Value);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_ulong(QueryValue(Handle, TEST_BASE_NAME L"1"), 1002UL);
    Value = TEST_VALUE(1);
    Error = WmiSetSingleItemA(Handle,
                              "KmtWmiUser1",
                              TEST_ITEM_ID,
                              TEST_VERSION,
                              sizeof(Value),
                              &Value);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_ulong(QueryValue(Handle, TEST_BASE_NAME L"1"), (ULONG)TEST_VALUE(1));
    ok_eq_ulong(QueryValue(Handle, TEST_BASE_NAME L"0"), (ULONG)TEST_VALUE(0));
    ok_eq_ulong(QueryValue(Handle, TEST_BASE_NAME L"2"), (ULONG)TEST_VALUE(2));

    /* The errors of the driver */
    Error = WmiSetSingleInstanceW(Handle, TEST_BASE_NAME L"1", TEST_VERSION, 1, &Value);
    ok_eq_ulong(Error, (ULONG)ERROR_WMI_SET_FAILURE);
    Error = WmiSetSingleItemW(Handle,
                              TEST_BASE_NAME L"1",
                              TEST_ITEM_ID + 1,
                              TEST_VERSION,
                              sizeof(Value),
                              &Value);
    ok_eq_ulong(Error, (ULONG)ERROR_WMI_READ_ONLY);

    Error = WmiSetSingleInstanceW(Handle, TEST_BASE_NAME L"3", TEST_VERSION, sizeof(Value), &Value);
    ok_eq_ulong(Error, (ULONG)ERROR_WMI_INSTANCE_NOT_FOUND);
}

static
VOID
Test_Method(
    _In_ WMIHANDLE Handle)
{
    UCHAR Input[5] = { 1, 2, 3, 4, 5 };
    UCHAR Output[16];
    ULONG Size, Error;

    FillMemory(Output, sizeof(Output), 0xcc);
    Size = sizeof(Output);
    Error = WmiExecuteMethodW(Handle,
                              TEST_BASE_NAME L"0",
                              TEST_METHOD_SUM,
                              sizeof(Input),
                              Input,
                              &Size,
                              Output);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_ulong(Size, (ULONG)(sizeof(ULONG) + sizeof(Input)));
    ok_eq_ulong(*(PULONG)Output, 15UL);
    ok_eq_uint(Output[8], 15);
    ok_eq_uint(Output[9], 0xcc);

    /* No input */
    Size = sizeof(Output);
    Error = WmiExecuteMethodA(Handle, "KmtWmiUser2", TEST_METHOD_SUM, 0, NULL, &Size, Output);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_ulong(Size, (ULONG)sizeof(ULONG));
    ok_eq_ulong(*(PULONG)Output, 0UL);

    /* Not enough room */
    Size = sizeof(ULONG);
    Error = WmiExecuteMethodW(Handle,
                              TEST_BASE_NAME L"0",
                              TEST_METHOD_SUM,
                              sizeof(Input),
                              Input,
                              &Size,
                              Output);
    ok_eq_ulong(Error, (ULONG)ERROR_INSUFFICIENT_BUFFER);
    ok_eq_ulong(Size, (ULONG)(sizeof(ULONG) + sizeof(Input)));

    Error = WmiExecuteMethodW(Handle, TEST_BASE_NAME L"0", TEST_METHOD_FAIL, 0, NULL, NULL, NULL);
    ok_eq_ulong(Error, (ULONG)ERROR_BUSY);
    Error = WmiExecuteMethodW(Handle, TEST_BASE_NAME L"0", 77, 0, NULL, NULL, NULL);
    ok_eq_ulong(Error, (ULONG)ERROR_WMI_ITEMID_NOT_FOUND);
}

static
VOID
Test_Multiple(
    _In_ WMIHANDLE Handle)
{
    LPCWSTR Names[] = { TEST_BASE_NAME L"2", TEST_BASE_NAME L"9", TEST_BASE_NAME L"0" };
    LPCSTR AnsiNames[] = { "KmtWmiUser2", "KmtWmiUser9", "KmtWmiUser0" };
    ULONG64 Buffer[128];
    PWNODE_SINGLE_INSTANCE Instance;
    PWNODE_ALL_DATA AllData;
    ULONG Size, Needed, Error, i;
    WMIHANDLE Handles[3], EventHandle;
    WCHAR Name[32];
    BOOL IsAnsi;

    EventHandle = OpenBlock(&TestEventGuid, WMIGUID_NOTIFICATION);
    Handles[0] = Handle;
    Handles[2] = Handle;

    for (IsAnsi = FALSE; IsAnsi <= TRUE; IsAnsi++)
    {
        /* This one can't be queried, so it has no part in the answer */
        Handles[1] = EventHandle;
        Needed = 0;
        Error = IsAnsi ? WmiQueryAllDataMultipleA(Handles, 3, &Needed, NULL) :
                         WmiQueryAllDataMultipleW(Handles, 3, &Needed, NULL);
        ok_eq_ulong(Error, (ULONG)ERROR_INSUFFICIENT_BUFFER);
        ok(Needed <= sizeof(Buffer), "Needed = %lu\n", Needed);

        Size = sizeof(Buffer);
        Error = IsAnsi ? WmiQueryAllDataMultipleA(Handles, 3, &Size, Buffer) :
                         WmiQueryAllDataMultipleW(Handles, 3, &Size, Buffer);
        ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
        ok(Size <= Needed, "Size = %lu, Needed = %lu\n", Size, Needed);
        AllData = (PWNODE_ALL_DATA)Buffer;
        for (i = 0; (i < 2) && (Error == ERROR_SUCCESS); i++)
        {
            ok_eq_ulong(AllData->InstanceCount, (ULONG)TEST_INSTANCES);
            ok(!!(AllData->WnodeHeader.Flags & WNODE_FLAG_ANSI_INSTANCENAMES) == IsAnsi,
               "Wrong format\n");
            ReadName(&AllData->WnodeHeader,
                     *(PULONG)((PUCHAR)AllData + AllData->OffsetInstanceNameOffsets),
                     Name);
            ok_eq_wstr(Name, TEST_BASE_NAME L"0");
            ok(!!AllData->WnodeHeader.Linkage == !i, "Linkage = %lu\n",
               AllData->WnodeHeader.Linkage);
            AllData = (PWNODE_ALL_DATA)((PUCHAR)AllData + AllData->WnodeHeader.Linkage);
        }

        Handles[1] = Handle;
        Size = sizeof(Buffer);
        Error = IsAnsi ? WmiQuerySingleInstanceMultipleA(Handles, AnsiNames, 3, &Size, Buffer) :
                         WmiQuerySingleInstanceMultipleW(Handles, Names, 3, &Size, Buffer);
        ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
        Instance = (PWNODE_SINGLE_INSTANCE)Buffer;
        for (i = 0; (i < 2) && (Error == ERROR_SUCCESS); i++)
        {
            ok_eq_ulong(*(PULONG)((PUCHAR)Instance + Instance->DataBlockOffset),
                        (ULONG)TEST_VALUE(i ? 0 : 2));
            ReadName(&Instance->WnodeHeader, Instance->OffsetInstanceName, Name);
            ok_eq_wstr(Name, i ? TEST_BASE_NAME L"0" : TEST_BASE_NAME L"2");
            ok(!!Instance->WnodeHeader.Linkage == !i, "Linkage = %lu\n",
               Instance->WnodeHeader.Linkage);
            Instance = (PWNODE_SINGLE_INSTANCE)((PUCHAR)Instance + Instance->WnodeHeader.Linkage);
        }

        /* None of them exists */
        Size = sizeof(Buffer);
        Error = IsAnsi ? WmiQuerySingleInstanceMultipleA(Handles, &AnsiNames[1], 1, &Size, Buffer) :
                         WmiQuerySingleInstanceMultipleW(Handles, &Names[1], 1, &Size, Buffer);
        ok_eq_ulong(Error, (ULONG)ERROR_WMI_GUID_NOT_FOUND);
    }

    WmiCloseBlock(EventHandle);
}

/* Drivers only collect expensive data as long as somebody has the data block open */
static
VOID
Test_Collection(VOID)
{
    WMIHANDLE Handles[3];
    HANDLE Duplicate = NULL;
    ULONG Error;

    CheckCollectionsOn(0);

    Handles[0] = OpenBlock(&TestDataGuid, WMIGUID_QUERY);
    CheckCollectionsOn(1);
    Handles[1] = OpenBlock(&TestDataGuid, WMIGUID_SET);
    CheckCollectionsOn(1);
    ok(DuplicateHandle(GetCurrentProcess(),
                       Handles[1],
                       GetCurrentProcess(),
                       &Duplicate,
                       0,
                       FALSE,
                       DUPLICATE_SAME_ACCESS),
       "DuplicateHandle failed: %lu\n", GetLastError());

    WmiCloseBlock(Handles[0]);
    CheckCollectionsOn(1);
    WmiCloseBlock(Handles[1]);
    CheckCollectionsOn(1);
    CloseHandle(Duplicate);
    CheckCollectionsOn(0);

    /* Waiting for events or checking the access doesn't collect */
    Handles[2] = OpenBlock(&TestDataGuid, WMIGUID_NOTIFICATION);
    CheckEventsOn(1);
    CheckCollectionsOn(0);
    WmiCloseBlock(Handles[2]);
    CheckEventsOn(0);
    Error = WmiNotificationRegistrationW((LPGUID)&TestDataGuid,
                                         TRUE,
                                         NULL,
                                         0,
                                         NOTIFICATION_CHECK_ACCESS);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    CheckCollectionsOn(0);

    /* And it can be turned on again */
    Handles[0] = OpenBlock(&TestDataGuid, WMIGUID_EXECUTE);
    CheckCollectionsOn(1);
    WmiCloseBlock(Handles[0]);
    CheckCollectionsOn(0);
}

static
VOID
Test_Registration(VOID)
{
    LPGUID Guid = (LPGUID)&TestEventGuid;
    static TEST_RECEIVER Receiver, Other;
    ULONG Error;

    Receiver.Event = CreateEventW(NULL, TRUE, FALSE, NULL);
    Other.Event = CreateEventW(NULL, TRUE, FALSE, NULL);
    Other.IsAnsi = TRUE;

    CheckEventsOn(0);
    Error = WmiNotificationRegistrationW(Guid,
                                         TRUE,
                                         EventCallback,
                                         (ULONG_PTR)&Receiver,
                                         NOTIFICATION_CALLBACK_DIRECT);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    CheckEventsOn(1);

    ResetReceiver(&Receiver, 1);
    WriteEvents(1, 1, 0x10, sizeof(ULONG));
    CheckReceiver(&Receiver, TEST_BASE_NAME L"1", 0x10);
    ok(IsEqualGUID(&Receiver.Guid, &TestEventGuid), "Wrong GUID\n");
    ok(Receiver.ThreadId != GetCurrentThreadId(), "Called by the same thread\n");

    /* Many at once, all in order */
    ResetReceiver(&Receiver, 100);
    WriteEvents(100, 2, 0x20, sizeof(ULONG));
    CheckReceiver(&Receiver, TEST_BASE_NAME L"2", 0x20);

    /* More than the first buffer has room for */
    ResetReceiver(&Receiver, 1);
    WriteEvents(1, 0, 0x30, 0x9000);
    CheckReceiver(&Receiver, TEST_BASE_NAME L"0", 0x30);
    ok_eq_ulong(Receiver.Sizes[0], 0x9000UL);

    /* A second registration with ANSI names, both get all events */
    Error = WmiNotificationRegistrationA(Guid,
                                         TRUE,
                                         OtherEventCallback,
                                         (ULONG_PTR)&Other,
                                         NOTIFICATION_CALLBACK_DIRECT);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    Error = WmiNotificationRegistrationA(Guid,
                                         TRUE,
                                         OtherEventCallback,
                                         (ULONG_PTR)&Other,
                                         NOTIFICATION_CALLBACK_DIRECT);
    ok_eq_ulong(Error, (ULONG)ERROR_WMI_ALREADY_ENABLED);
    CheckEventsOn(1);

    ResetReceiver(&Receiver, 10);
    ResetReceiver(&Other, 10);
    WriteEvents(10, 1, 0x40, sizeof(ULONG));
    CheckReceiver(&Receiver, TEST_BASE_NAME L"1", 0x40);
    CheckReceiver(&Other, TEST_BASE_NAME L"1", 0x40);

    /* An unknown callback only works if there is no choice */
    Error = WmiNotificationRegistrationW(Guid, FALSE, &Other, 0, 0);
    ok_eq_ulong(Error, (ULONG)ERROR_WMI_ALREADY_DISABLED);
    Error = WmiNotificationRegistrationW(Guid, FALSE, OtherEventCallback, 0, 0);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);

    ResetReceiver(&Receiver, 1);
    ResetReceiver(&Other, 1);
    WriteEvents(1, 0, 0x50, sizeof(ULONG));
    CheckReceiver(&Receiver, TEST_BASE_NAME L"0", 0x50);
    ok_eq_long(Other.Count, 0L);

    Error = WmiNotificationRegistrationW(Guid, FALSE, &Other, 0, 0);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    Error = WmiNotificationRegistrationW(Guid, FALSE, EventCallback, 0, 0);
    ok_eq_ulong(Error, (ULONG)ERROR_WMI_ALREADY_DISABLED);
    CheckEventsOn(0);

    /* A callback may remove itself */
    ResetReceiver(&Receiver, 1);
    Receiver.IsRemovedByCallback = TRUE;
    Error = WmiNotificationRegistrationW(Guid,
                                         TRUE,
                                         EventCallback,
                                         (ULONG_PTR)&Receiver,
                                         NOTIFICATION_CALLBACK_DIRECT);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    WriteEvents(3, 0, 0x60, sizeof(ULONG));
    CheckReceiver(&Receiver, TEST_BASE_NAME L"0", 0x60);
    CheckEventsOn(0);

    /* Only checks if we could */
    Error = WmiNotificationRegistrationW(Guid, TRUE, NULL, 0, NOTIFICATION_CHECK_ACCESS);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    CheckEventsOn(0);

    CloseHandle(Receiver.Event);
    CloseHandle(Other.Event);
}

static
DWORD
WINAPI
ReceiveThread(
    _In_ PVOID Parameter)
{
    static TEST_RECEIVER Receiver;
    HANDLE Handle = Parameter;

    ZeroMemory(&Receiver, sizeof(Receiver));
    return WmiReceiveNotificationsW(1, &Handle, EventCallback, (ULONG_PTR)&Receiver);
}

static
VOID
Test_Receive(VOID)
{
    static TEST_RECEIVER Receiver;
    HANDLE Handles[3];
    DWORD Error, ExitCode;
    HANDLE Thread;
    ULONG Index;

    Receiver.Event = CreateEventW(NULL, TRUE, FALSE, NULL);
    Handles[0] = OpenBlock(&TestEventGuid, WMIGUID_NOTIFICATION | SYNCHRONIZE);
    Handles[1] = OpenBlock(&TestDataGuid, WMIGUID_NOTIFICATION);
    Handles[2] = Handles[0];
    CheckEventsOn(2);

    /* The kernel keeps events until we ask for them */
    ResetReceiver(&Receiver, 5);
    WriteEvents(5, 1, 0x70, sizeof(ULONG));
    ok_eq_ulong(WaitForSingleObject(Handles[0], TEST_TIMEOUT), (ULONG)WAIT_OBJECT_0);
    Sleep(200);
    Error = WmiReceiveNotificationsW(3, Handles, EventCallback, (ULONG_PTR)&Receiver);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    CheckReceiver(&Receiver, TEST_BASE_NAME L"1", 0x70);
    ok_eq_ulong(WaitForSingleObject(Handles[0], 0), (ULONG)WAIT_TIMEOUT);

    /* The answer has room for 4096 bytes at first, this needs more */
    ResetReceiver(&Receiver, 100);
    Receiver.IsAnsi = TRUE;
    WriteEvents(100, 2, 0x80, 0x100);
    Sleep(500);
    Error = WmiReceiveNotificationsA(2, Handles, EventCallback, (ULONG_PTR)&Receiver);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    CheckReceiver(&Receiver, TEST_BASE_NAME L"2", 0x80);

    /* Events may refer to an instance of another data block */
    ResetReceiver(&Receiver, 1);
    Receiver.IsAnsi = FALSE;
    Index = 2;
    Error = KmtSendUlongToDriver(IOCTL_WRITE_REFERENCE, Index);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    Error = WmiReceiveNotificationsW(2, Handles, EventCallback, (ULONG_PTR)&Receiver);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    CheckReceiver(&Receiver, TEST_BASE_NAME L"2", TEST_VALUE(2));
    ok(IsEqualGUID(&Receiver.Guid, &TestDataGuid), "Wrong GUID\n");

    /* The queue has room for 512 KB, and later events say how many were lost */
    ResetReceiver(&Receiver, 0);
    WriteEvents(10, 0, 0x90, 0x10000);
    Sleep(1000);
    Error = WmiReceiveNotificationsW(1, Handles, EventCallback, (ULONG_PTR)&Receiver);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_long(Receiver.Count, 7L);
    ok_eq_ulong(Receiver.Lost, 3UL);
    ok_eq_ulong(Receiver.Values[0], 0x90UL);
    ok_eq_ulong(Receiver.Values[6], 0x96UL);

    /* Closing the handle ends the wait */
    Thread = CreateThread(NULL, 0, ReceiveThread, Handles[0], 0, NULL);
    ok(Thread != NULL, "CreateThread failed: %lu\n", GetLastError());
    ok_eq_ulong(WaitForSingleObject(Thread, 500), (ULONG)WAIT_TIMEOUT);
    WmiCloseBlock(Handles[0]);
    ok_eq_ulong(WaitForSingleObject(Thread, TEST_TIMEOUT), (ULONG)WAIT_OBJECT_0);
    ok(GetExitCodeThread(Thread, &ExitCode), "GetExitCodeThread failed\n");
    ok_eq_ulong(ExitCode, (ULONG)ERROR_INVALID_HANDLE);
    CloseHandle(Thread);

    /* So does another wait for the same handle */
    Thread = CreateThread(NULL, 0, ReceiveThread, Handles[1], 0, NULL);
    ok(Thread != NULL, "CreateThread failed: %lu\n", GetLastError());
    ok_eq_ulong(WaitForSingleObject(Thread, 500), (ULONG)WAIT_TIMEOUT);
    CloseHandle(CreateThread(NULL, 0, ReceiveThread, Handles[1], 0, NULL));
    ok_eq_ulong(WaitForSingleObject(Thread, TEST_TIMEOUT), (ULONG)WAIT_OBJECT_0);
    ok(GetExitCodeThread(Thread, &ExitCode), "GetExitCodeThread failed\n");
    ok_eq_ulong(ExitCode, (ULONG)ERROR_INVALID_HANDLE);
    CloseHandle(Thread);

    WmiCloseBlock(Handles[1]);
    CheckEventsOn(0);
    CloseHandle(Receiver.Event);
}

static
ULONG
CountGuid(
    _In_ const GUID *Guid)
{
    ULONG Count = 0, Found = 0, Error, i;
    LPGUID Guids;

    /* A few more in case that somebody opens a data block in the meantime */
    Error = WmiEnumerateGuids(NULL, &Count);
    if (Error != ERROR_SUCCESS)
        ok_eq_ulong(Error, (ULONG)ERROR_MORE_DATA);
    Count += 16;

    Guids = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Count * sizeof(*Guids));
    if (!Guids)
        return MAXULONG;

    Error = WmiEnumerateGuids(Guids, &Count);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    for (i = 0; (i < Count) && (Error == ERROR_SUCCESS); i++)
    {
        if (IsEqualGUID(&Guids[i], Guid))
            Found++;
    }

    HeapFree(GetProcessHeap(), 0, Guids);
    return Found;
}

static
VOID
CheckExpensive(
    _In_ WMIHANDLE Handle,
    _In_ BOOLEAN Expected)
{
    WMIGUIDINFORMATION Information;
    ULONG Error;

    FillMemory(&Information, sizeof(Information), 0x55);
    Error = WmiQueryGuidInformation(Handle, &Information);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_uint(Information.IsExpensive, Expected);
    ok_eq_uint(Information.IsEventOnly, 0x55);
}

static
VOID
Test_Guids(
    _In_ WMIHANDLE Handle)
{
    WMIHANDLE EventHandle;
    ULONG Error;

    ok_eq_ulong(CountGuid(&TestDataGuid), 1UL);
    ok_eq_ulong(CountGuid(&TestEventGuid), 1UL);

    CheckExpensive(Handle, TRUE);

    /* Events have no data to query */
    Error = WmiOpenBlock((LPGUID)&TestEventGuid, WMIGUID_QUERY, &EventHandle);
    ok_eq_ulong(Error, (ULONG)ERROR_WMI_GUID_NOT_FOUND);
}

static
VOID
Test_Mof(
    _In_ ULONG Expected)
{
    PMOFRESOURCEINFOW Resources;
    PMOFRESOURCEINFOA AnsiResources;
    ULONG Error, Count, AnsiCount, Found = 0, i;
    PCWSTR FileName;

    Error = WmiMofEnumerateResourcesW(NULL, &Count, &Resources);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;

    Error = WmiMofEnumerateResourcesA(NULL, &AnsiCount, &AnsiResources);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
    {
        WmiFreeBuffer(Resources);
        return;
    }
    ok_eq_ulong(AnsiCount, Count);

    for (i = 0; i < Count; i++)
    {
        if (wcscmp(Resources[i].ResourceName, TEST_MOF_NAME))
            continue;

        /* The service has the path of our driver */
        Found++;
        FileName = wcsrchr(Resources[i].ImagePath, L'\\');
        ok(FileName && !_wcsicmp(FileName + 1, L"IoWmiUser_drv.sys"),
           "ImagePath = %ls\n", Resources[i].ImagePath);
        ok_eq_ulong(GetFileAttributesW(Resources[i].ImagePath) == INVALID_FILE_ATTRIBUTES, 0UL);
        ok_eq_ulong(Resources[i].ResourceSize, 0UL);
        ok_eq_pointer(Resources[i].ResourceBuffer, NULL);
        if (i < AnsiCount)
            ok(!strcmp(AnsiResources[i].ResourceName, "IoWmiUserMof"),
               "ResourceName = %s\n", AnsiResources[i].ResourceName);
    }
    ok_eq_ulong(Found, Expected);

    WmiFreeBuffer(AnsiResources);
    WmiFreeBuffer(Resources);
}

static ULONG TraceEvents, TraceMessages;

static
VOID
WINAPI
TraceCallback(
    PEVENT_TRACE Event)
{
    if (IsEqualGUID(&Event->Header.Guid, &TestTraceGuid))
    {
        ok_eq_ulong(Event->MofLength, (ULONG)(2 * sizeof(ULONG)));
        ok_eq_hex(*(PULONG)Event->MofData, TEST_TRACE_DATA);
        ok_eq_ulong(Event->Header.ProcessId, GetCurrentProcessId());
        TraceEvents++;
    }
    else if (IsEqualGUID(&Event->Header.Guid, &TestMessageGuid))
    {
        ok(Event->Header.TimeStamp.QuadPart != 0, "The message has no time\n");
        TraceMessages++;
    }
}

static
VOID
Test_Trace(VOID)
{
    struct
    {
        EVENT_TRACE_PROPERTIES Properties;
        WCHAR SessionName[64];
        WCHAR FileName[MAX_PATH];
    } Session;
    TRACEHANDLE Handle, Consumer;
    EVENT_TRACE_LOGFILEW Logfile;
    DWORD Error, Length = 0;

    ZeroMemory(&Session, sizeof(Session));
    Session.Properties.Wnode.BufferSize = sizeof(Session);
    Session.Properties.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    Session.Properties.LogFileMode = EVENT_TRACE_FILE_MODE_SEQUENTIAL;
    Session.Properties.LoggerNameOffset =
        (ULONG)((PUCHAR)Session.SessionName - (PUCHAR)&Session);
    Session.Properties.LogFileNameOffset = (ULONG)((PUCHAR)Session.FileName - (PUCHAR)&Session);
    GetTempPathW(MAX_PATH - 16, Session.FileName);
    lstrcatW(Session.FileName, L"iowmiuser.etl");

    Error = StartTraceW(&Handle, TEST_SESSION_NAME, &Session.Properties);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;

    Error = KmtSendBufferToDriver(IOCTL_WRITE_TRACE, &Handle, sizeof(Handle), &Length);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);

    Error = ControlTraceW(Handle, NULL, &Session.Properties, EVENT_TRACE_CONTROL_STOP);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    ok_eq_ulong(Session.Properties.EventsLost, 0UL);

    ZeroMemory(&Logfile, sizeof(Logfile));
    Logfile.LogFileName = Session.FileName;
    Logfile.EventCallback = TraceCallback;
    Consumer = OpenTraceW(&Logfile);
    ok(Consumer != INVALID_PROCESSTRACE_HANDLE, "OpenTrace failed with %lu\n", GetLastError());
    Error = ProcessTrace(&Consumer, 1, NULL, NULL);
    ok_eq_ulong(Error, (ULONG)ERROR_SUCCESS);
    CloseTrace(Consumer);
    DeleteFileW(Session.FileName);

    ok_eq_ulong(TraceEvents, 1UL);
    ok_eq_ulong(TraceMessages, 1UL);
}

START_TEST(IoWmiUser)
{
    static const ULONG AllAccess = WMIGUID_QUERY | WMIGUID_SET | WMIGUID_EXECUTE;
    WMIHANDLE Handle, LastHandle = NULL;
    DWORD Error;

    Error = KmtLoadAndOpenDriver(L"IoWmiUser", FALSE);
    ok_eq_int(Error, ERROR_SUCCESS);
    if (Error)
        return;

    Handle = OpenBlock(&TestDataGuid, AllAccess);
    if (!skip(Handle != NULL, "No data block\n"))
    {
        Test_AllData(Handle);
        Test_Changes(Handle);
        Test_Method(Handle);
        Test_Multiple(Handle);
        Test_Guids(Handle);
        Test_Mof(1);
        WmiCloseBlock(Handle);

        Test_Collection();
        Test_Registration();
        Test_Receive();
        Test_Trace();
        LastHandle = OpenBlock(&TestDataGuid, WMIGUID_QUERY);
    }

    KmtCloseDriver();
    KmtUnloadDriver();

    Test_Mof(0);

    /* The data block is known until the last handle is closed, but nobody provides it */
    ok_eq_ulong(CountGuid(&TestEventGuid), 0UL);
    if (LastHandle)
    {
        ok_eq_ulong(CountGuid(&TestDataGuid), 1UL);
        CheckExpensive(LastHandle, FALSE);
        WmiCloseBlock(LastHandle);
    }
    ok_eq_ulong(CountGuid(&TestDataGuid), 0UL);
}

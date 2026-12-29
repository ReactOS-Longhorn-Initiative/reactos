/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for the WMI data that ACPI firmware provides
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <wmium.h>

/* The device is in WmiAcpi.asl */
#define TEST_GUID(Number) \
    { 0x7c3a5c10, 0x53d1, 0x4e0a, { 0x9a, 0x41, 0x6f, 0x0b, 0x8e, 0x2d, 0x11, Number } }

static GUID IntegerGuid = TEST_GUID(1);
static GUID StringGuid = TEST_GUID(2);
static GUID MethodGuid = TEST_GUID(3);
static GUID EventGuid = TEST_GUID(4);
static GUID PackageGuid = TEST_GUID(5);

/* The methods of the device */
#define METHOD_ECHO     1
#define METHOD_NOTHING  2
#define METHOD_NOTIFY   3
#define METHOD_STATE    4

typedef struct _TEST_STATE
{
    ULONG Collecting;
    ULONG EventsOn;
} TEST_STATE, *PTEST_STATE;

static HANDLE EventArrived;
static ULONG EventData[2];
static ULONG EventSize;

/* The instance names have the device in front, and the index at the end */
static WCHAR InstanceNames[3][256];

static
BOOL
GetNames(void)
{
    ULONG64 Buffer[512];
    PWNODE_ALL_DATA AllData = (PWNODE_ALL_DATA)Buffer;
    ULONG Size = sizeof(Buffer);
    PULONG NameOffsets;
    PUSHORT Name;
    WMIHANDLE Block;
    ULONG Error, i;

    Error = WmiOpenBlock(&IntegerGuid, WMIGUID_QUERY, &Block);
    if (Error == ERROR_WMI_GUID_NOT_FOUND)
    {
        skip("No device from WmiAcpi.asl\n");
        return FALSE;
    }
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return FALSE;

    Error = WmiQueryAllDataW(Block, &Size, Buffer);
    ok_long(Error, ERROR_SUCCESS);
    WmiCloseBlock(Block);
    if (Error != ERROR_SUCCESS)
        return FALSE;

    ok_long(AllData->InstanceCount, 3);
    ok(!(AllData->WnodeHeader.Flags & WNODE_FLAG_FIXED_INSTANCE_SIZE), "Only one size\n");
    if (AllData->InstanceCount != 3)
        return FALSE;

    NameOffsets = (PULONG)((PUCHAR)Buffer + AllData->OffsetInstanceNameOffsets);
    for (i = 0; i < 3; i++)
    {
        ok_long(AllData->OffsetInstanceDataAndLength[i].LengthInstanceData, sizeof(ULONG));
        Name = (PUSHORT)((PUCHAR)Buffer + NameOffsets[i]);
        CopyMemory(InstanceNames[i], Name + 1, min(*Name, sizeof(InstanceNames[i]) - 2));
        ok(!_wcsnicmp(InstanceNames[i], L"ACPI\\PNP0C14\\", 13),
           "Unexpected name %S\n", InstanceNames[i]);
    }

    return TRUE;
}

static
ULONG
CallMethod(
    _In_ ULONG MethodId,
    _In_reads_bytes_(InputSize) PVOID Input,
    _In_ ULONG InputSize,
    _Out_writes_bytes_(*OutputSize) PVOID Output,
    _Inout_ PULONG OutputSize)
{
    WMIHANDLE Block;
    ULONG Error;

    Error = WmiOpenBlock(&MethodGuid, WMIGUID_EXECUTE, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return Error;

    Error = WmiExecuteMethodW(Block,
                              InstanceNames[0],
                              MethodId,
                              InputSize,
                              Input,
                              OutputSize,
                              Output);
    WmiCloseBlock(Block);
    return Error;
}

static
void
CheckState(
    _In_ ULONG Collecting,
    _In_ ULONG EventsOn)
{
    TEST_STATE State = { 0x55, 0x55 };
    ULONG Size = sizeof(State);
    ULONG Unused = 0;

    ok_long(CallMethod(METHOD_STATE, &Unused, sizeof(Unused), &State, &Size), ERROR_SUCCESS);
    ok_long(Size, sizeof(State));
    ok_long(State.Collecting, Collecting);
    ok_long(State.EventsOn, EventsOn);
}

static
ULONG
QueryInstance(
    _In_ GUID *Guid,
    _In_ PCWSTR Name,
    _Out_writes_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize)
{
    ULONG64 Buffer[128];
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Buffer;
    ULONG Size = sizeof(Buffer);
    WMIHANDLE Block;
    ULONG Error;

    FillMemory(Data, DataSize, 0x55);
    Error = WmiOpenBlock(Guid, WMIGUID_QUERY, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return 0;

    Error = WmiQuerySingleInstanceW(Block, Name, &Size, Buffer);
    ok_long(Error, ERROR_SUCCESS);
    WmiCloseBlock(Block);
    if (Error != ERROR_SUCCESS)
        return 0;

    CopyMemory(Data,
               (PUCHAR)Buffer + Instance->DataBlockOffset,
               min(DataSize, Instance->SizeDataBlock));
    return Instance->SizeDataBlock;
}

static
ULONG
SetInstance(
    _In_ GUID *Guid,
    _In_ PCWSTR Name,
    _In_reads_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize)
{
    WMIHANDLE Block;
    ULONG Error;

    Error = WmiOpenBlock(Guid, WMIGUID_SET, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return Error;

    Error = WmiSetSingleInstanceW(Block, Name, 1, DataSize, Data);
    WmiCloseBlock(Block);
    return Error;
}

static
void
Test_Integers(void)
{
    ULONG Value, OldValue, i;

    for (i = 0; i < 3; i++)
    {
        ok_long(QueryInstance(&IntegerGuid, InstanceNames[i], &OldValue, sizeof(OldValue)),
                sizeof(OldValue));

        Value = 0x12340000 + i;
        ok_long(SetInstance(&IntegerGuid, InstanceNames[i], &Value, sizeof(Value)), ERROR_SUCCESS);
        Value = 0;
        QueryInstance(&IntegerGuid, InstanceNames[i], &Value, sizeof(Value));
        ok_hex(Value, 0x12340000 + i);

        ok_long(SetInstance(&IntegerGuid, InstanceNames[i], &OldValue, sizeof(OldValue)),
                ERROR_SUCCESS);
    }
}

static
void
Test_Strings(void)
{
    static const struct
    {
        USHORT Length;
        WCHAR Text[9];
    } NewText = { sizeof(NewText.Text), L"New text" };
    static const USHORT TooLong[2] = { 100, 'x' };
    WCHAR OldText[64], Text[64];
    ULONG OldSize;

    /* A counted string, the terminator is part of it */
    OldSize = QueryInstance(&StringGuid, InstanceNames[0], OldText, sizeof(OldText));
    ok_long(OldSize, OldText[0] + sizeof(USHORT));
    ok_long(OldText[OldSize / sizeof(WCHAR) - 1], UNICODE_NULL);

    ok_long(SetInstance(&StringGuid, InstanceNames[0], (PVOID)&NewText, sizeof(NewText)),
            ERROR_SUCCESS);
    ok_long(QueryInstance(&StringGuid, InstanceNames[0], Text, sizeof(Text)), sizeof(NewText));
    ok(!memcmp(Text, &NewText, sizeof(NewText)), "Wrong text %S\n", &Text[1]);

    /* The length has to fit into the data */
    ok(SetInstance(&StringGuid, InstanceNames[0], (PVOID)TooLong, sizeof(TooLong)) != ERROR_SUCCESS,
       "Bad string was set\n");
    ok_long(QueryInstance(&StringGuid, InstanceNames[0], Text, sizeof(Text)), sizeof(NewText));

    ok_long(SetInstance(&StringGuid, InstanceNames[0], OldText, OldSize), ERROR_SUCCESS);
}

/* 0x11223344, "abc", a buffer with 1, 2, 3 and 0x55667788 */
static
void
Test_Package(void)
{
    static const UCHAR Expected[] =
    {
        0x44, 0x33, 0x22, 0x11,
        8, 0, 'a', 0, 'b', 0, 'c', 0, 0, 0,
        1, 2, 3,
        0, 0, 0,
        0x88, 0x77, 0x66, 0x55
    };
    UCHAR Data[64];
    ULONG Size, i;

    Size = QueryInstance(&PackageGuid, InstanceNames[0], Data, sizeof(Data));
    ok_long(Size, sizeof(Expected));
    for (i = 0; i < sizeof(Expected); i++)
    {
        /* The gap in front of the last integer has no meaning */
        if (i < 17 || i >= 20)
            ok(Data[i] == Expected[i], "Data[%lu] = 0x%x\n", i, Data[i]);
    }
}

static
void
Test_Methods(void)
{
    static const UCHAR Input[] = { 5, 4, 3, 2, 1 };
    UCHAR Output[16];
    ULONG Size, Error;

    Size = sizeof(Output);
    Error = CallMethod(METHOD_ECHO, (PVOID)Input, sizeof(Input), Output, &Size);
    ok_long(Error, ERROR_SUCCESS);
    ok_long(Size, sizeof(Input));
    ok(!memcmp(Output, Input, sizeof(Input)), "Wrong output\n");

    /* A short buffer is told how much it takes */
    Size = 2;
    Error = CallMethod(METHOD_ECHO, (PVOID)Input, sizeof(Input), Output, &Size);
    ok_long(Error, ERROR_INSUFFICIENT_BUFFER);
    ok(Size >= sizeof(Input), "Size = %lu\n", Size);

    /* Without one the result is lost */
    Size = 0;
    Error = CallMethod(METHOD_ECHO, (PVOID)Input, sizeof(Input), NULL, &Size);
    ok_long(Error, ERROR_SUCCESS);
    ok_long(Size, 0);

    Size = sizeof(Output);
    Error = CallMethod(METHOD_NOTHING, (PVOID)Input, sizeof(Input), Output, &Size);
    ok_long(Error, ERROR_SUCCESS);
}

static
void
Test_Collection(void)
{
    WMIHANDLE Block;
    ULONG Error;

    /* The string is expensive, so the firmware hears who wants it */
    CheckState(FALSE, FALSE);
    Error = WmiOpenBlock(&StringGuid, WMIGUID_QUERY, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error == ERROR_SUCCESS)
    {
        CheckState(TRUE, FALSE);
        WmiCloseBlock(Block);
    }
    CheckState(FALSE, FALSE);
}

static
VOID
WINAPI
EventCallback(
    _In_ PWNODE_HEADER Wnode,
    _In_ ULONG_PTR Context)
{
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Wnode;

    if (!IsEqualGUID(&Wnode->Guid, &EventGuid) || !(Wnode->Flags & WNODE_FLAG_SINGLE_INSTANCE))
        return;

    EventSize = Instance->SizeDataBlock;
    CopyMemory(EventData,
               (PUCHAR)Wnode + Instance->DataBlockOffset,
               min(EventSize, sizeof(EventData)));
    SetEvent(EventArrived);
}

static
void
Test_Events(void)
{
    ULONG Value = 0xabcd1234, Size, Error;
    ULONG Unused;

    EventArrived = CreateEventW(NULL, FALSE, FALSE, NULL);
    Error = WmiNotificationRegistrationW(&EventGuid,
                                         TRUE,
                                         EventCallback,
                                         0,
                                         NOTIFICATION_CALLBACK_DIRECT);
    ok_long(Error, ERROR_SUCCESS);
    CheckState(FALSE, TRUE);

    /* _WED gets the value of Notify, and returns it with our own */
    Size = sizeof(Unused);
    ok_long(CallMethod(METHOD_NOTIFY, &Value, sizeof(Value), &Unused, &Size), ERROR_SUCCESS);
    ok_long(WaitForSingleObject(EventArrived, 5000), WAIT_OBJECT_0);
    ok_long(EventSize, sizeof(EventData));
    ok_hex(EventData[0], 0xbe);
    ok_hex(EventData[1], Value);

    ok_long(WmiNotificationRegistrationW(&EventGuid, FALSE, EventCallback, 0, 0), ERROR_SUCCESS);
    CheckState(FALSE, FALSE);
    CloseHandle(EventArrived);
}

START_TEST(WmiAcpi)
{
    if (!GetNames())
        return;

    Test_Integers();
    Test_Strings();
    Test_Package();
    Test_Methods();
    Test_Collection();
    Test_Events();
}

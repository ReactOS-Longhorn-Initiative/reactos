/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for listing and describing the WMI data blocks
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <winioctl.h>
#include <wmium.h>

static GUID SMBiosGuid =
    { 0x8f680850, 0xa584, 0x11d1, { 0xbf, 0x38, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
/* Nobody provides this one */
static GUID UnknownGuid =
    { 0x3b0c7e52, 0x61da, 0x4f38, { 0x9a, 0x27, 0xd4, 0x10, 0x85, 0xee, 0x6b, 0x93 } };

#define LIST_DATA_BLOCKS    0x224134
#define DESCRIBE_DATA_BLOCK 0x224138

#define LIST_HEADER_SIZE    8
#define LIST_ENTRY_SIZE     36

/* Every call returns its error and also sets it */
#define ok_wmi(Call, Expected) \
    do \
    { \
        ULONG Error_; \
        SetLastError(0xdeadbeef); \
        Error_ = (Call); \
        ok(Error_ == (Expected), \
           #Call " returned %lu, expected %lu\n", Error_, (ULONG)(Expected)); \
        ok(GetLastError() == Error_, #Call " set %lu, returned %lu\n", GetLastError(), Error_); \
    } while (0)

/* Other processes may open data blocks at any time, so ask again if there are more */
static
LPGUID
ListGuids(
    _Out_ PULONG Count)
{
    LPGUID Guids = NULL;
    ULONG Error, i;

    *Count = 0;
    for (i = 0; i < 10; i++)
    {
        Error = WmiEnumerateGuids(Guids, Count);
        if (Error != ERROR_MORE_DATA)
            break;

        if (Guids)
            HeapFree(GetProcessHeap(), 0, Guids);
        *Count += 8;
        Guids = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, *Count * sizeof(*Guids));
        if (!Guids)
            return NULL;
    }

    ok_long(Error, ERROR_SUCCESS);
    return Guids;
}

static
ULONG
CountGuid(
    _In_ const GUID *Guid)
{
    ULONG Count, Found = 0, i;
    LPGUID Guids;

    Guids = ListGuids(&Count);
    if (!Guids)
        return 0;

    for (i = 0; i < Count; i++)
    {
        if (IsEqualGUID(&Guids[i], Guid))
            Found++;
    }

    HeapFree(GetProcessHeap(), 0, Guids);
    return Found;
}

static
void
Test_Enumerate(void)
{
    ULONG Total = 0, Count, i, j;
    GUID Guids[2], Filler;
    LPGUID AllGuids;

    ok_wmi(WmiEnumerateGuids(NULL, &Total), ERROR_MORE_DATA);
    ok(Total != 0, "No data blocks\n");

    /* The list is only optional if it has no entries */
    Count = 1;
    ok_wmi(WmiEnumerateGuids(NULL, &Count), ERROR_INVALID_PARAMETER);
    ok_long(Count, 1);
    Count = 0xffffffff;
    ok_wmi(WmiEnumerateGuids(NULL, &Count), ERROR_INVALID_PARAMETER);
    ok_long(Count, 0xffffffff);

    /* A list without entries isn't touched */
    FillMemory(&Filler, sizeof(Filler), 0x55);
    FillMemory(Guids, sizeof(Guids), 0x55);
    Count = 0;
    ok_wmi(WmiEnumerateGuids(Guids, &Count), ERROR_MORE_DATA);
    ok(Count != 0, "No data blocks\n");
    ok(IsEqualGUID(&Guids[0], &Filler), "The list was written\n");

    /* A short one gets what fits */
    if (Total > 1)
    {
        Count = 1;
        ok_wmi(WmiEnumerateGuids(Guids, &Count), ERROR_MORE_DATA);
        ok(Count > 1, "Count = %lu\n", Count);
        ok(!IsEqualGUID(&Guids[0], &Filler), "The list was not written\n");
        ok(IsEqualGUID(&Guids[1], &Filler), "Too much was written\n");
    }

    /* No GUID is there twice, even if several drivers have it */
    AllGuids = ListGuids(&Count);
    if (AllGuids)
    {
        ok(Count != 0, "No data blocks\n");
        for (i = 0; i < Count; i++)
        {
            for (j = 0; j < i; j++)
            {
                ok(!IsEqualGUID(&AllGuids[i], &AllGuids[j]),
                   "%s is listed twice\n", wine_dbgstr_guid(&AllGuids[i]));
            }
        }
        HeapFree(GetProcessHeap(), 0, AllGuids);
    }

    ok_long(CountGuid(&SMBiosGuid), 1);
    ok_long(CountGuid(&UnknownGuid), 0);
}

/* Data blocks that nobody provides are known as long as somebody waits for their events */
static
void
Test_OpenGuids(void)
{
    WMIHANDLE Handles[2];
    ULONG Error;

    ok_wmi(WmiOpenBlock(&UnknownGuid, WMIGUID_QUERY, &Handles[0]), ERROR_WMI_GUID_NOT_FOUND);
    ok_long(CountGuid(&UnknownGuid), 0);

    Error = WmiOpenBlock(&UnknownGuid, WMIGUID_NOTIFICATION, &Handles[0]);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;
    ok_long(CountGuid(&UnknownGuid), 1);

    Error = WmiOpenBlock(&UnknownGuid, WMIGUID_NOTIFICATION, &Handles[1]);
    ok_long(Error, ERROR_SUCCESS);
    ok_long(CountGuid(&UnknownGuid), 1);
    WmiCloseBlock(Handles[0]);
    if (Error == ERROR_SUCCESS)
    {
        ok_long(CountGuid(&UnknownGuid), 1);
        WmiCloseBlock(Handles[1]);
    }

    /* This one is provided and open */
    Error = WmiOpenBlock(&SMBiosGuid, WMIGUID_NOTIFICATION, &Handles[0]);
    ok_long(Error, ERROR_SUCCESS);
    if (Error == ERROR_SUCCESS)
    {
        ok_long(CountGuid(&SMBiosGuid), 1);
        WmiCloseBlock(Handles[0]);
    }
}

static
void
Test_Information(void)
{
    WMIGUIDINFORMATION Information;
    WMIHANDLE Block;
    HANDLE Event;
    ULONG Error;

    FillMemory(&Information, sizeof(Information), 0x55);
    ok_wmi(WmiQueryGuidInformation(NULL, &Information), ERROR_INVALID_HANDLE);
    ok_wmi(WmiQueryGuidInformation((WMIHANDLE)(ULONG_PTR)0xdead0, &Information),
           ERROR_INVALID_HANDLE);
    Event = CreateEventW(NULL, TRUE, FALSE, NULL);
    ok_wmi(WmiQueryGuidInformation(Event, &Information), ERROR_INVALID_HANDLE);
    CloseHandle(Event);
    ok_long(Information.IsExpensive, 0x55);

    /* Only one field is set, whatever the size says */
    Error = WmiOpenBlock(&SMBiosGuid, WMIGUID_QUERY, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error == ERROR_SUCCESS)
    {
        ok_wmi(WmiQueryGuidInformation(Block, &Information), ERROR_SUCCESS);
        ok_long(Information.Size, 0x55555555);
        ok_long(Information.IsExpensive, FALSE);
        ok_long(Information.IsEventOnly, 0x55);
        WmiCloseBlock(Block);

        Information.IsExpensive = 0x55;
        ok_wmi(WmiQueryGuidInformation(Block, &Information), ERROR_INVALID_HANDLE);
        ok_long(Information.IsExpensive, 0x55);
    }

    /* The handle needs access for queries */
    Error = WmiOpenBlock(&SMBiosGuid, WMIGUID_SET, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error == ERROR_SUCCESS)
    {
        ok_wmi(WmiQueryGuidInformation(Block, &Information), ERROR_ACCESS_DENIED);
        ok_long(Information.IsExpensive, 0x55);
        WmiCloseBlock(Block);
    }

    /* A handle for events never has it */
    Error = WmiOpenBlock(&UnknownGuid, WMIGUID_NOTIFICATION, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error == ERROR_SUCCESS)
    {
        ok_wmi(WmiQueryGuidInformation(Block, &Information), ERROR_ACCESS_DENIED);
        WmiCloseBlock(Block);
    }
    ok_wmi(WmiOpenBlock(&UnknownGuid, WMIGUID_NOTIFICATION | WMIGUID_QUERY, &Block),
           ERROR_INVALID_PARAMETER);
}

static
void
Test_FreeBuffer(void)
{
    PVOID Buffer;

    SetLastError(0xdeadbeef);
    WmiFreeBuffer(NULL);
    ok_long(GetLastError(), 0xdeadbeef);

    /* The buffers come from the process heap */
    Buffer = HeapAlloc(GetProcessHeap(), 0, 0x100);
    ok(Buffer != NULL, "HeapAlloc failed\n");
    WmiFreeBuffer(Buffer);
    ok_long(GetLastError(), 0xdeadbeef);
    ok(HeapValidate(GetProcessHeap(), 0, NULL), "The heap is damaged\n");
}

static
ULONG
SendRequest(
    _In_ HANDLE Device,
    _In_ ULONG IoControlCode,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputSize,
    _In_ ULONG OutputSize,
    _Out_ PULONG ReturnSize)
{
    *ReturnSize = 0;
    if (DeviceIoControl(Device,
                        IoControlCode,
                        Buffer,
                        InputSize,
                        Buffer,
                        OutputSize,
                        ReturnSize,
                        NULL))
    {
        return ERROR_SUCCESS;
    }

    return GetLastError();
}

static
void
Test_ListRequest(
    _In_ HANDLE Device)
{
    static const ULONG Sizes[] =
    {
        LIST_HEADER_SIZE,
        LIST_HEADER_SIZE + 1,
        LIST_HEADER_SIZE + LIST_ENTRY_SIZE - 1,
        LIST_HEADER_SIZE + LIST_ENTRY_SIZE,
        LIST_HEADER_SIZE + LIST_ENTRY_SIZE + 1,
        LIST_HEADER_SIZE + 2 * LIST_ENTRY_SIZE - 1
    };
    ULONG Buffer[32];
    ULONG ReturnSize, Expected, i;

    ok_long(SendRequest(Device, LIST_DATA_BLOCKS, Buffer, 0, 0, &ReturnSize),
            ERROR_INSUFFICIENT_BUFFER);
    ok_long(SendRequest(Device, LIST_DATA_BLOCKS, Buffer, 0, LIST_HEADER_SIZE - 1, &ReturnSize),
            ERROR_INSUFFICIENT_BUFFER);
    ok_long(ReturnSize, 0);

    for (i = 0; i < _countof(Sizes); i++)
    {
        winetest_push_context("Size %lu", Sizes[i]);

        /* The input doesn't matter */
        FillMemory(Buffer, sizeof(Buffer), 0x55);
        Expected = (Sizes[i] - LIST_HEADER_SIZE) / LIST_ENTRY_SIZE;
        ok_long(SendRequest(Device, LIST_DATA_BLOCKS, Buffer, 0, Sizes[i], &ReturnSize),
                ERROR_SUCCESS);
        ok_long(ReturnSize, LIST_HEADER_SIZE + Expected * LIST_ENTRY_SIZE);
        ok(Buffer[0] >= Expected, "Total = %lu\n", Buffer[0]);
        ok_long(Buffer[1], Expected);
        ok_long(Buffer[ReturnSize / sizeof(ULONG)], 0x55555555);

        winetest_pop_context();
    }
}

static
void
Test_DescribeRequest(
    _In_ HANDLE Device)
{
    WMIHANDLE Block;
    ULONG ReturnSize;
    ULONG64 Buffer[4] = { 0 };
    ULONG Error;

    ok_long(SendRequest(Device, DESCRIBE_DATA_BLOCK, Buffer, 16, 0, &ReturnSize),
            ERROR_INSUFFICIENT_BUFFER);
    ok_long(SendRequest(Device, DESCRIBE_DATA_BLOCK, Buffer, 16, 15, &ReturnSize),
            ERROR_INSUFFICIENT_BUFFER);
    ok_long(SendRequest(Device, DESCRIBE_DATA_BLOCK, Buffer, 16, 16, &ReturnSize),
            ERROR_INVALID_HANDLE);
    ok_long(ReturnSize, 0);

    Error = WmiOpenBlock(&SMBiosGuid, WMIGUID_QUERY, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;

    FillMemory(Buffer, sizeof(Buffer), 0x55);
    Buffer[0] = (ULONG_PTR)Block;
    ok_long(SendRequest(Device, DESCRIBE_DATA_BLOCK, Buffer, 16, 16, &ReturnSize), ERROR_SUCCESS);
    ok_long(ReturnSize, 16);
    ok_long(*(PUCHAR)&Buffer[1], FALSE);

    /* A bigger buffer changes nothing */
    Buffer[0] = (ULONG_PTR)Block;
    ok_long(SendRequest(Device, DESCRIBE_DATA_BLOCK, Buffer, 32, 32, &ReturnSize), ERROR_SUCCESS);
    ok_long(ReturnSize, 16);

    WmiCloseBlock(Block);
}

static
void
Test_Device(void)
{
    HANDLE Device;

    Device = CreateFileW(L"\\\\.\\WMIDataDevice",
                         GENERIC_READ | GENERIC_WRITE,
                         0,
                         NULL,
                         OPEN_EXISTING,
                         0,
                         NULL);
    ok(Device != INVALID_HANDLE_VALUE, "Cannot open the WMI device: %lu\n", GetLastError());
    if (Device == INVALID_HANDLE_VALUE)
        return;

    Test_ListRequest(Device);
    Test_DescribeRequest(Device);
    CloseHandle(Device);
}

START_TEST(WmiGuids)
{
    Test_Enumerate();
    Test_OpenGuids();
    Test_Information();
    Test_FreeBuffer();
    Test_Device();
}

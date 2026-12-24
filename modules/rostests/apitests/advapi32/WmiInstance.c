/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for the WMI functions that work on a single instance
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <wmium.h>

static GUID SMBiosGuid =
    { 0x8f680850, 0xa584, 0x11d1, { 0xbf, 0x38, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
static const WCHAR UnknownName[] = L"NoSuchInstance";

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

static
WMIHANDLE
OpenBlock(
    _In_ ULONG DesiredAccess)
{
    WMIHANDLE Handle;
    ULONG Error;

    Error = WmiOpenBlock(&SMBiosGuid, DesiredAccess, &Handle);
    if (Error != ERROR_SUCCESS)
    {
        skip("Cannot open the SMBIOS data block with access 0x%lx: %lu\n", DesiredAccess, Error);
        return NULL;
    }

    return Handle;
}

static
PVOID
QueryAllData(
    _In_ WMIHANDLE Handle)
{
    ULONG Error, Size = 0;
    PVOID Buffer;

    Error = WmiQueryAllDataW(Handle, &Size, NULL);
    ok_long(Error, ERROR_INSUFFICIENT_BUFFER);

    Buffer = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!Buffer)
        return NULL;

    Error = WmiQueryAllDataW(Handle, &Size, Buffer);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
    {
        HeapFree(GetProcessHeap(), 0, Buffer);
        return NULL;
    }

    return Buffer;
}

/* Gets the name of the only instance */
static
BOOL
GetInstanceName(
    _Out_writes_(Count) PWSTR Name,
    _In_ ULONG Count)
{
    PWNODE_ALL_DATA AllData;
    PUSHORT Counted;
    WMIHANDLE Handle;
    BOOL Result = FALSE;

    Handle = OpenBlock(WMIGUID_QUERY);
    if (!Handle)
        return FALSE;

    AllData = QueryAllData(Handle);
    if (AllData)
    {
        ok(AllData->WnodeHeader.ProviderId != 0, "ProviderId is 0\n");
        ok(AllData->OffsetInstanceNameOffsets != 0, "The instance has no name\n");
        if (AllData->OffsetInstanceNameOffsets)
        {
            Counted = (PUSHORT)((PUCHAR)AllData +
                                *(PULONG)((PUCHAR)AllData + AllData->OffsetInstanceNameOffsets));
            if (*Counted / sizeof(WCHAR) < Count)
            {
                ZeroMemory(Name, Count * sizeof(WCHAR));
                CopyMemory(Name, Counted + 1, *Counted);
                Result = TRUE;
            }
        }

        HeapFree(GetProcessHeap(), 0, AllData);
    }

    WmiCloseBlock(Handle);
    return Result;
}

static
void
Test_Parameters(void)
{
    WMIHANDLE Handle;
    UCHAR Buffer[256];
    ULONG Size = sizeof(Buffer);

    Handle = OpenBlock(WMIGUID_QUERY);
    if (!Handle)
        return;

    ok_wmi(WmiQuerySingleInstanceW(Handle, NULL, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQuerySingleInstanceA(Handle, NULL, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQuerySingleInstanceW(Handle, UnknownName, NULL, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQuerySingleInstanceW(Handle, UnknownName, NULL, NULL), ERROR_INVALID_PARAMETER);
    Size = 0x80000000;
    ok_wmi(WmiQuerySingleInstanceW(Handle, UnknownName, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_long(Size, 0x80000000);

    ok_wmi(WmiSetSingleInstanceW(Handle, NULL, 1, 4, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiSetSingleInstanceA(Handle, NULL, 1, 4, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiSetSingleInstanceW(Handle, UnknownName, 1, 4, NULL), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiSetSingleInstanceW(Handle, UnknownName, 1, 0, NULL), ERROR_INVALID_PARAMETER);

    ok_wmi(WmiSetSingleItemW(Handle, NULL, 1, 1, 4, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiSetSingleItemA(Handle, NULL, 1, 1, 4, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiSetSingleItemW(Handle, UnknownName, 1, 1, 4, NULL), ERROR_INVALID_PARAMETER);

    Size = sizeof(Buffer);
    ok_long(WmiExecuteMethodA(Handle, NULL, 1, 0, NULL, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiExecuteMethodW(Handle, NULL, 1, 0, NULL, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiExecuteMethodW(Handle, UnknownName, 1, 4, NULL, &Size, Buffer),
           ERROR_INVALID_PARAMETER);
    ok_wmi(WmiExecuteMethodW(Handle, UnknownName, 1, 0, NULL, NULL, Buffer),
           ERROR_INVALID_PARAMETER);
    Size = 0x80000000;
    ok_wmi(WmiExecuteMethodW(Handle, UnknownName, 1, 0, NULL, &Size, Buffer),
           ERROR_INVALID_PARAMETER);

    WmiCloseBlock(Handle);
}

static
void
Test_Handles(
    _In_ PCWSTR Name)
{
    WMIHANDLE Handle;
    ULONG Value = 0, Size = 0;
    HANDLE Event;

    ok_wmi(WmiQuerySingleInstanceW(NULL, Name, &Size, NULL), ERROR_INVALID_HANDLE);
    ok_wmi(WmiSetSingleInstanceW(NULL, Name, 1, sizeof(Value), &Value), ERROR_INVALID_HANDLE);
    ok_wmi(WmiSetSingleItemW(NULL, Name, 1, 1, sizeof(Value), &Value), ERROR_INVALID_HANDLE);
    ok_wmi(WmiExecuteMethodW(NULL, Name, 1, 0, NULL, &Size, NULL), ERROR_INVALID_HANDLE);

    /* A handle for something else */
    Event = CreateEventW(NULL, FALSE, FALSE, NULL);
    ok_wmi(WmiQuerySingleInstanceW(Event, Name, &Size, NULL), ERROR_INVALID_HANDLE);
    CloseHandle(Event);

    /* Each kind of request needs its own access right */
    Handle = OpenBlock(WMIGUID_QUERY);
    if (Handle)
    {
        ok_wmi(WmiSetSingleInstanceW(Handle, Name, 1, sizeof(Value), &Value), ERROR_ACCESS_DENIED);
        ok_wmi(WmiSetSingleItemW(Handle, Name, 1, 1, sizeof(Value), &Value), ERROR_ACCESS_DENIED);
        ok_wmi(WmiExecuteMethodW(Handle, Name, 1, 0, NULL, &Size, NULL), ERROR_ACCESS_DENIED);
        WmiCloseBlock(Handle);
    }

    Handle = OpenBlock(WMIGUID_SET);
    if (Handle)
    {
        ok_wmi(WmiQuerySingleInstanceW(Handle, Name, &Size, NULL), ERROR_ACCESS_DENIED);
        WmiCloseBlock(Handle);
    }
}

static
void
Test_Query(
    _In_ PCWSTR Name)
{
    PWNODE_SINGLE_INSTANCE Instance;
    ULONG Needed, Size, Offset, Length, i;
    PWNODE_ALL_DATA AllData;
    WCHAR OtherCase[64];
    CHAR AnsiName[64];
    WMIHANDLE Handle;
    PUSHORT Counted;

    Handle = OpenBlock(WMIGUID_QUERY);
    if (!Handle)
        return;

    Size = 0;
    ok_wmi(WmiQuerySingleInstanceW(Handle, UnknownName, &Size, NULL), ERROR_WMI_INSTANCE_NOT_FOUND);
    ok_long(Size, 0);
    ok_wmi(WmiQuerySingleInstanceA(Handle, "NoSuchInstance", &Size, NULL),
           ERROR_WMI_INSTANCE_NOT_FOUND);
    ok_wmi(WmiQuerySingleInstanceW(Handle, L"", &Size, NULL), ERROR_WMI_INSTANCE_NOT_FOUND);

    Needed = 0;
    ok_wmi(WmiQuerySingleInstanceW(Handle, Name, &Needed, NULL), ERROR_INSUFFICIENT_BUFFER);
    ok(Needed > sizeof(*Instance), "Needed = %lu\n", Needed);

    Instance = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Needed);
    AllData = QueryAllData(Handle);
    if (!Instance || !AllData)
    {
        skip("No memory or no data\n");
        goto Exit;
    }

    /* Short buffers stay the way they are */
    for (i = 1; i < 4; i++)
    {
        FillMemory(Instance, Needed, 0xcc);
        Size = (i == 1) ? 1 : (i == 2) ? sizeof(*Instance) : Needed - 1;
        ok_wmi(WmiQuerySingleInstanceW(Handle, Name, &Size, Instance), ERROR_INSUFFICIENT_BUFFER);
        ok_long(Size, Needed);
        ok_long(Instance->WnodeHeader.BufferSize, 0xcccccccc);
    }

    Size = Needed;
    ok_wmi(WmiQuerySingleInstanceW(Handle, Name, &Size, Instance), ERROR_SUCCESS);
    ok_long(Size, Needed);
    ok_long(Instance->WnodeHeader.BufferSize, Size);
    ok_long(Instance->WnodeHeader.ProviderId, AllData->WnodeHeader.ProviderId);
    ok(IsEqualGUID(&Instance->WnodeHeader.Guid, &SMBiosGuid), "Wrong GUID\n");
    ok(Instance->WnodeHeader.Flags & WNODE_FLAG_SINGLE_INSTANCE,
       "Flags = 0x%lx\n", Instance->WnodeHeader.Flags);
    ok(Instance->WnodeHeader.Flags & WNODE_FLAG_STATIC_INSTANCE_NAMES,
       "Flags = 0x%lx\n", Instance->WnodeHeader.Flags);
    ok(!(Instance->WnodeHeader.Flags & WNODE_FLAG_ANSI_INSTANCENAMES),
       "Flags = 0x%lx\n", Instance->WnodeHeader.Flags);
    ok_long(Instance->InstanceIndex, 0);
    ok_long(Instance->DataBlockOffset % 8, 0);

    /* It has to be the same data that a query for all instances returns */
    if (AllData->WnodeHeader.Flags & WNODE_FLAG_FIXED_INSTANCE_SIZE)
    {
        Offset = AllData->DataBlockOffset;
        Length = AllData->FixedInstanceSize;
    }
    else
    {
        Offset = AllData->OffsetInstanceDataAndLength[0].OffsetInstanceData;
        Length = AllData->OffsetInstanceDataAndLength[0].LengthInstanceData;
    }

    ok_long(Instance->SizeDataBlock, Length);
    if ((Instance->SizeDataBlock == Length) && (Instance->DataBlockOffset + Length <= Size))
    {
        ok(!memcmp((PUCHAR)Instance + Instance->DataBlockOffset, (PUCHAR)AllData + Offset, Length),
           "The data differs\n");
    }

    /* Upper and lower case are the same */
    StringCchCopyW(OtherCase, _countof(OtherCase), Name);
    _wcsupr(OtherCase);
    Size = Needed;
    ok_wmi(WmiQuerySingleInstanceW(Handle, OtherCase, &Size, Instance), ERROR_SUCCESS);
    _wcslwr(OtherCase);
    Size = Needed;
    ok_wmi(WmiQuerySingleInstanceW(Handle, OtherCase, &Size, Instance), ERROR_SUCCESS);

    WideCharToMultiByte(CP_ACP, 0, Name, -1, AnsiName, sizeof(AnsiName), NULL, NULL);
    Size = Needed;
    ok_wmi(WmiQuerySingleInstanceA(Handle, AnsiName, &Size, Instance), ERROR_SUCCESS);
    ok(Instance->WnodeHeader.Flags & WNODE_FLAG_ANSI_INSTANCENAMES,
       "Flags = 0x%lx\n", Instance->WnodeHeader.Flags);
    Counted = (PUSHORT)((PUCHAR)Instance + Instance->OffsetInstanceName);
    ok(!strncmp((PCSTR)(Counted + 1), AnsiName, strlen(AnsiName)), "Wrong ANSI name\n");

Exit:
    if (AllData)
        HeapFree(GetProcessHeap(), 0, AllData);
    if (Instance)
        HeapFree(GetProcessHeap(), 0, Instance);
    WmiCloseBlock(Handle);
}

/* The SMBIOS tables can't be changed and have no methods */
static
void
Test_ReadOnly(
    _In_ PCWSTR Name)
{
    ULONG Value = 0, Size = 0;
    WMIHANDLE Handle;

    Handle = OpenBlock(WMIGUID_SET);
    if (Handle)
    {
        ok_wmi(WmiSetSingleInstanceW(Handle, Name, 1, sizeof(Value), &Value), ERROR_WMI_READ_ONLY);
        ok_wmi(WmiSetSingleItemW(Handle, Name, 1, 1, sizeof(Value), &Value), ERROR_WMI_READ_ONLY);
        ok_wmi(WmiSetSingleInstanceW(Handle, UnknownName, 1, sizeof(Value), &Value),
               ERROR_WMI_INSTANCE_NOT_FOUND);
        ok_wmi(WmiSetSingleInstanceA(Handle, "NoSuchInstance", 1, sizeof(Value), &Value),
               ERROR_WMI_INSTANCE_NOT_FOUND);
        ok_wmi(WmiSetSingleItemW(Handle, UnknownName, 1, 1, sizeof(Value), &Value),
               ERROR_WMI_ITEMID_NOT_FOUND);
        ok_wmi(WmiSetSingleItemA(Handle, "NoSuchInstance", 1, 1, sizeof(Value), &Value),
               ERROR_WMI_ITEMID_NOT_FOUND);
        WmiCloseBlock(Handle);
    }

    Handle = OpenBlock(WMIGUID_EXECUTE);
    if (Handle)
    {
        ok_wmi(WmiExecuteMethodW(Handle, Name, 1, 0, NULL, &Size, NULL), ERROR_INVALID_FUNCTION);
        ok_wmi(WmiExecuteMethodW(Handle, Name, 1, sizeof(Value), &Value, NULL, NULL),
               ERROR_INVALID_FUNCTION);
        ok_wmi(WmiExecuteMethodW(Handle, UnknownName, 1, 0, NULL, &Size, NULL),
               ERROR_WMI_ITEMID_NOT_FOUND);
        ok_wmi(WmiExecuteMethodA(Handle, "NoSuchInstance", 1, 0, NULL, &Size, NULL),
               ERROR_WMI_ITEMID_NOT_FOUND);
        WmiCloseBlock(Handle);
    }
}

START_TEST(WmiInstance)
{
    WCHAR Name[64];

    Test_Parameters();

    if (!GetInstanceName(Name, _countof(Name)))
    {
        skip("Cannot get the name of the SMBIOS instance\n");
        return;
    }

    ok_wstr(Name, L"SMBiosData");
    Test_Handles(Name);
    Test_Query(Name);
    Test_ReadOnly(Name);
}

/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for WMI queries of several data blocks and for instance names
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <stdio.h>
#include <winioctl.h>
#include <wmium.h>

static GUID SMBiosGuid =
    { 0x8f680850, 0xa584, 0x11d1, { 0xbf, 0x38, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };
/* The geometry of a disk, its instances have the names of the disk devices */
static GUID GeometryGuid =
    { 0x25007f51, 0x57c2, 0x11d1, { 0xa5, 0x28, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };

#define FILE_TO_INSTANCE_NAME   0x22811c
#define READ_DATA_BLOCKS        0x22812c
#define READ_INSTANCES          0x228130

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
void
Test_Parameters(void)
{
    WMIHANDLE Handles[1] = { NULL };
    LPCWSTR Names[1] = { L"Name" };
    LPCSTR AnsiNames[1] = { "Name" };
    ULONG64 Buffer[32];
    ULONG Size;

    Size = sizeof(Buffer);
    ok_wmi(WmiQueryAllDataMultipleW(Handles, 0, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQueryAllDataMultipleA(Handles, 0, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQueryAllDataMultipleW(Handles, 0x1000, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQueryAllDataMultipleW(Handles, 0xffffffff, &Size, Buffer), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQuerySingleInstanceMultipleW(Handles, Names, 0, &Size, Buffer),
           ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQuerySingleInstanceMultipleA(Handles, AnsiNames, 0, &Size, Buffer),
           ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQuerySingleInstanceMultipleW(Handles, Names, 0x1000, &Size, Buffer),
           ERROR_INVALID_PARAMETER);
    ok_wmi(WmiQuerySingleInstanceMultipleA(Handles, AnsiNames, 0x1000, &Size, Buffer),
           ERROR_INVALID_PARAMETER);
    ok_long(Size, sizeof(Buffer));

    /* Bad handles only have no data */
    ok_wmi(WmiQueryAllDataMultipleW(Handles, 1, &Size, Buffer), ERROR_WMI_GUID_NOT_FOUND);
    ok_wmi(WmiQueryAllDataMultipleA(Handles, 1, &Size, Buffer), ERROR_WMI_GUID_NOT_FOUND);
    ok_wmi(WmiQuerySingleInstanceMultipleW(Handles, Names, 1, &Size, Buffer),
           ERROR_WMI_GUID_NOT_FOUND);
    ok_wmi(WmiQuerySingleInstanceMultipleA(Handles, AnsiNames, 1, &Size, Buffer),
           ERROR_WMI_GUID_NOT_FOUND);
}

static
void
Test_SMBios(void)
{
    LPCWSTR Names[3] = { L"SMBiosData", L"NoSuchInstance", L"smbiosdata" };
    LPCSTR AnsiNames[3] = { "SMBiosData", "NoSuchInstance", "smbiosdata" };
    PWNODE_SINGLE_INSTANCE Instance;
    ULONG Single = 0, Size, Needed, Error, i;
    WMIHANDLE Handles[3];
    PWNODE_ALL_DATA AllData;
    PUSHORT Counted;
    PVOID Buffer;

    Error = WmiOpenBlock(&SMBiosGuid, WMIGUID_QUERY, &Handles[0]);
    if (Error != ERROR_SUCCESS)
    {
        skip("Cannot open the SMBIOS data block: %lu\n", Error);
        return;
    }

    Handles[1] = NULL;
    Handles[2] = Handles[0];

    ok_wmi(WmiQueryAllDataW(Handles[0], &Single, NULL), ERROR_INSUFFICIENT_BUFFER);
    Needed = 0;
    ok_wmi(WmiQueryAllDataMultipleW(Handles, 3, &Needed, NULL), ERROR_INSUFFICIENT_BUFFER);
    ok(Needed >= 2 * Single, "Needed = %lu, Single = %lu\n", Needed, Single);

    Buffer = HeapAlloc(GetProcessHeap(), 0, Needed);
    if (!Buffer)
    {
        WmiCloseBlock(Handles[0]);
        return;
    }

    Size = Needed;
    ok_wmi(WmiQueryAllDataMultipleW(Handles, 3, &Size, Buffer), ERROR_SUCCESS);
    ok_long(Size, Needed);
    AllData = Buffer;
    ok(AllData->WnodeHeader.Linkage != 0, "Only one node\n");
    ok(AllData->WnodeHeader.Linkage < Size, "Linkage = %lu\n", AllData->WnodeHeader.Linkage);
    if (AllData->WnodeHeader.Linkage && (AllData->WnodeHeader.Linkage < Size))
    {
        AllData = (PWNODE_ALL_DATA)((PUCHAR)AllData + AllData->WnodeHeader.Linkage);
        ok(IsEqualGUID(&AllData->WnodeHeader.Guid, &SMBiosGuid), "Wrong GUID\n");
        ok_long(AllData->WnodeHeader.Linkage, 0);
        ok_long(AllData->InstanceCount, 1);
    }

    /* Too short for both, but also with room for one of them */
    Size = Needed - 1;
    ok_wmi(WmiQueryAllDataMultipleW(Handles, 3, &Size, Buffer), ERROR_INSUFFICIENT_BUFFER);
    ok(Size >= Needed, "Size = %lu, Needed = %lu\n", Size, Needed);
    Size = sizeof(WNODE_TOO_SMALL);
    ok_wmi(WmiQueryAllDataMultipleA(Handles, 3, &Size, Buffer), ERROR_INSUFFICIENT_BUFFER);
    ok_long(Size, Needed);

    /* Single instances, case doesn't matter */
    Handles[1] = Handles[0];
    for (i = 0; i < 2; i++)
    {
        Size = Needed;
        if (i)
        {
            ok_wmi(WmiQuerySingleInstanceMultipleA(Handles, AnsiNames, 3, &Size, Buffer),
                   ERROR_SUCCESS);
        }
        else
        {
            ok_wmi(WmiQuerySingleInstanceMultipleW(Handles, Names, 3, &Size, Buffer),
                   ERROR_SUCCESS);
        }

        Instance = Buffer;
        ok(Instance->WnodeHeader.Linkage != 0, "Only one node\n");
        ok(!!(Instance->WnodeHeader.Flags & WNODE_FLAG_ANSI_INSTANCENAMES) == (i == 1),
           "Flags = 0x%lx\n", Instance->WnodeHeader.Flags);
        Counted = (PUSHORT)((PUCHAR)Instance + Instance->OffsetInstanceName);
        if (i)
            ok(!_strnicmp((PCHAR)(Counted + 1), "SMBiosData", 10), "Wrong name\n");
        else
            ok(!_wcsnicmp((PWCHAR)(Counted + 1), L"SMBiosData", 10), "Wrong name\n");
    }

    Size = 0;
    ok_wmi(WmiQuerySingleInstanceMultipleW(Handles, Names, 3, &Size, NULL),
           ERROR_INSUFFICIENT_BUFFER);
    ok(Size > sizeof(WNODE_TOO_SMALL), "Size = %lu\n", Size);

    HeapFree(GetProcessHeap(), 0, Buffer);
    WmiCloseBlock(Handles[0]);
}

static
void
Test_DeviceNames(void)
{
    WCHAR Name[32];
    CHAR AnsiName[32];

    FillMemory(Name, sizeof(Name), 0x55);
    ok_long(WmiDevInstToInstanceNameW(NULL, 0, L"ROOT\\TEST\\0", 12), 15);
    ok_long(WmiDevInstToInstanceNameW(Name, 14, L"ROOT\\TEST\\0", 12), 15);
    ok(Name[0] == 0x5555, "The name was written\n");
    ok_long(WmiDevInstToInstanceNameW(Name, 15, L"ROOT\\TEST\\0", 12), 15);
    ok_wstr(Name, L"ROOT\\TEST\\0_12");
    ok_long(WmiDevInstToInstanceNameW(Name, 32, L"", 0), 3);
    ok_wstr(Name, L"_0");
    ok_long(WmiDevInstToInstanceNameW(Name, 32, L"A", 0xffffffff), 5);
    ok_wstr(Name, L"A_-1");

    FillMemory(AnsiName, sizeof(AnsiName), 0x55);
    ok_long(WmiDevInstToInstanceNameA(NULL, 32, "ROOT\\TEST\\0", 3), 14);
    ok_long(WmiDevInstToInstanceNameA(AnsiName, 13, "ROOT\\TEST\\0", 3), 14);
    ok(AnsiName[0] == 0x55, "The name was written\n");
    ok_long(WmiDevInstToInstanceNameA(AnsiName, 14, "ROOT\\TEST\\0", 3), 14);
    ok_str(AnsiName, "ROOT\\TEST\\0_3");
}

/* The name of the first disk has to be one of the names that the geometry block has */
static
BOOL
HasInstance(
    _In_ WMIHANDLE Handle,
    _In_ PCWSTR Name)
{
    PWNODE_ALL_DATA AllData, Buffer;
    BOOL IsFound = FALSE;
    PULONG NameOffsets;
    PUSHORT Counted;
    ULONG Size = 0, i;

    WmiQueryAllDataW(Handle, &Size, NULL);
    Buffer = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!Buffer)
        return FALSE;

    if (WmiQueryAllDataW(Handle, &Size, Buffer) == ERROR_SUCCESS)
    {
        for (AllData = Buffer; ; )
        {
            NameOffsets = (PULONG)((PUCHAR)AllData + AllData->OffsetInstanceNameOffsets);
            for (i = 0; AllData->OffsetInstanceNameOffsets && (i < AllData->InstanceCount); i++)
            {
                Counted = (PUSHORT)((PUCHAR)AllData + NameOffsets[i]);
                if (!_wcsnicmp((PWCHAR)(Counted + 1), Name, *Counted / sizeof(WCHAR)))
                    IsFound = TRUE;
            }

            if (!AllData->WnodeHeader.Linkage)
                break;
            AllData = (PWNODE_ALL_DATA)((PUCHAR)AllData + AllData->WnodeHeader.Linkage);
        }
    }

    HeapFree(GetProcessHeap(), 0, Buffer);
    return IsFound;
}

static
void
Test_FileNames(void)
{
    ULONG Error, Size, Needed;
    WMIHANDLE Block, SMBios;
    CHAR AnsiName[MAX_PATH];
    WCHAR Name[MAX_PATH];
    HANDLE Disk, File;

    Disk = CreateFileW(L"\\\\.\\PhysicalDrive0",
                       0,
                       FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL,
                       OPEN_EXISTING,
                       0,
                       NULL);
    Error = WmiOpenBlock(&GeometryGuid, WMIGUID_QUERY, &Block);
    if ((Disk == INVALID_HANDLE_VALUE) || (Error != ERROR_SUCCESS))
    {
        skip("No disk or no disk geometry: %lu\n", Error);
        CloseHandle(Disk);
        return;
    }

    /* A short buffer is no error for the Unicode function */
    Needed = 0;
    ok_wmi(WmiFileHandleToInstanceNameW(Block, Disk, &Needed, NULL), ERROR_SUCCESS);
    ok(Needed > 5, "Needed = %lu\n", Needed);

    Size = _countof(Name);
    FillMemory(Name, sizeof(Name), 0x55);
    ok_wmi(WmiFileHandleToInstanceNameW(Block, Disk, &Size, Name), ERROR_SUCCESS);
    ok_long(Size, Needed);
    ok_long((ULONG)wcslen(Name), Needed - 3);
    ok(Name[Needed - 2] == UNICODE_NULL, "The list has no end\n");
    ok(HasInstance(Block, Name), "No instance with the name %S\n", Name);

    Size = _countof(AnsiName);
    ok_wmi(WmiFileHandleToInstanceNameA(Block, Disk, &Size, AnsiName), ERROR_SUCCESS);
    ok_long((ULONG)strlen(AnsiName), (ULONG)wcslen(Name));

    /* Other data blocks have no instance for the disk */
    Error = WmiOpenBlock(&SMBiosGuid, WMIGUID_QUERY, &SMBios);
    if (Error == ERROR_SUCCESS)
    {
        Size = _countof(Name);
        ok_wmi(WmiFileHandleToInstanceNameW(SMBios, Disk, &Size, Name),
               ERROR_WMI_INSTANCE_NOT_FOUND);
        WmiCloseBlock(SMBios);
    }

    /* The handles */
    Size = _countof(Name);
    ok_wmi(WmiFileHandleToInstanceNameW(Block, NULL, &Size, Name), ERROR_INVALID_HANDLE);
    ok_wmi(WmiFileHandleToInstanceNameW(NULL, Disk, &Size, Name), ERROR_INVALID_HANDLE);
    ok_wmi(WmiFileHandleToInstanceNameA(NULL, Disk, &Size, AnsiName), ERROR_INVALID_HANDLE);
    File = CreateEventW(NULL, TRUE, FALSE, NULL);
    ok_wmi(WmiFileHandleToInstanceNameW(Block, File, &Size, Name), ERROR_INVALID_HANDLE);
    CloseHandle(File);

    WmiCloseBlock(Block);
    CloseHandle(Disk);
}

static
ULONG
SendRequest(
    _In_ HANDLE Device,
    _In_ ULONG IoControlCode,
    _In_ PVOID Request,
    _In_ ULONG InputSize,
    _In_ ULONG OutputSize)
{
    UCHAR Output[0x100];
    ULONG ReturnSize;

    if (DeviceIoControl(Device,
                        IoControlCode,
                        Request,
                        InputSize,
                        Output,
                        OutputSize,
                        &ReturnSize,
                        NULL))
    {
        return ERROR_SUCCESS;
    }

    return GetLastError();
}

static
void
Test_Device(void)
{
    ULONG64 Request[8] = { 0 };
    PULONG Count = (PULONG)Request;
    WMIHANDLE Block;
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

    /* The sizes and the count */
    ok_long(SendRequest(Device, READ_DATA_BLOCKS, Request, 0, 0x100), ERROR_INVALID_PARAMETER);
    ok_long(SendRequest(Device, READ_DATA_BLOCKS, Request, 16, 0x100), ERROR_INVALID_PARAMETER);
    ok_long(SendRequest(Device, READ_INSTANCES, Request, 32, 0x100), ERROR_INVALID_PARAMETER);
    *Count = 1;
    ok_long(SendRequest(Device, READ_DATA_BLOCKS, Request, 16, 0x37), ERROR_INVALID_PARAMETER);
    ok_long(SendRequest(Device, READ_DATA_BLOCKS, Request, 15, 0x100), ERROR_INVALID_PARAMETER);
    ok_long(SendRequest(Device, READ_INSTANCES, Request, 31, 0x100), ERROR_INVALID_PARAMETER);
    ok_long(SendRequest(Device, READ_INSTANCES, Request, 32, 0x37), ERROR_INVALID_PARAMETER);
    *Count = 0x1000;
    ok_long(SendRequest(Device, READ_DATA_BLOCKS, Request, 16, 0x100), ERROR_INVALID_PARAMETER);
    *Count = 0x20000001;
    ok_long(SendRequest(Device, READ_DATA_BLOCKS, Request, 16, 0x100), ERROR_INVALID_PARAMETER);
    ok_long(SendRequest(Device, READ_INSTANCES, Request, 32, 0x100), ERROR_INVALID_PARAMETER);

    /* No valid handle */
    *Count = 1;
    ok_long(SendRequest(Device, READ_DATA_BLOCKS, Request, 16, 0x100), ERROR_WMI_GUID_NOT_FOUND);
    ok_long(SendRequest(Device, READ_INSTANCES, Request, 32, 0x100), ERROR_WMI_GUID_NOT_FOUND);

    /* The kernel must not trust the pointer to the name */
    if (WmiOpenBlock(&SMBiosGuid, WMIGUID_QUERY, &Block) == ERROR_SUCCESS)
    {
        Request[1] = (ULONG_PTR)Block;
        Request[2] = 0x00200020;
        Request[3] = 0x10;
        ok_long(SendRequest(Device, READ_INSTANCES, Request, 32, 0x100), ERROR_NOACCESS);
        Request[3] = (ULONG_PTR)0x80001000;
        ok_long(SendRequest(Device, READ_INSTANCES, Request, 32, 0x100), ERROR_NOACCESS);
        WmiCloseBlock(Block);
    }

    ok_long(SendRequest(Device, FILE_TO_INSTANCE_NAME, Request, 21, 0x100), ERROR_GEN_FAILURE);
    ok_long(SendRequest(Device, FILE_TO_INSTANCE_NAME, Request, 24, 0x100), ERROR_GEN_FAILURE);

    CloseHandle(Device);
}

START_TEST(WmiMultiple)
{
    Test_Parameters();
    Test_SMBios();
    Test_DeviceNames();
    Test_FileNames();
    Test_Device();
}

/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for how the WMI device checks the requests it gets
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <winioctl.h>
#include <wmium.h>

static GUID SMBiosGuid =
    { 0x8f680850, 0xa584, 0x11d1, { 0xbf, 0x38, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };

#define READ_INSTANCE   0x224004
#define WRITE_INSTANCE  0x228008
#define WRITE_ITEM      0x22800c
#define RUN_METHOD      0x228024

/* Big enough for the header, a name and some data */
#define REQUEST_SIZE 0x80
#define NAME_OFFSET 0x44
#define DATA_OFFSET 0x60

typedef union _WMI_REQUEST
{
    WNODE_SINGLE_INSTANCE Instance;
    WNODE_SINGLE_ITEM Item;
    ULONG64 Raw[REQUEST_SIZE / sizeof(ULONG64)];
} WMI_REQUEST, *PWMI_REQUEST;

static HANDLE Device;
static WMIHANDLE Block;

static
ULONG
SendRequest(
    _In_ ULONG IoControlCode,
    _In_ PWMI_REQUEST Request,
    _In_ ULONG InputSize,
    _In_ ULONG OutputSize)
{
    UCHAR Output[REQUEST_SIZE];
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

/* Prepares a request that only fails because there is no such instance */
static
void
InitRequest(
    _In_ ULONG IoControlCode,
    _Out_ PWMI_REQUEST Request)
{
    static const WCHAR Name[] = L"NoInstance";
    const USHORT NameLength = sizeof(Name) - sizeof(UNICODE_NULL);
    PUSHORT Counted;

    ZeroMemory(Request, sizeof(*Request));
    Request->Instance.WnodeHeader.BufferSize = REQUEST_SIZE;
    Request->Instance.WnodeHeader.KernelHandle = Block;
    Request->Instance.OffsetInstanceName = NAME_OFFSET;

    if ((IoControlCode == READ_INSTANCE) || (IoControlCode == WRITE_INSTANCE))
    {
        Request->Instance.WnodeHeader.Flags = WNODE_FLAG_SINGLE_INSTANCE;
        Request->Instance.DataBlockOffset = DATA_OFFSET;
        Request->Instance.SizeDataBlock = REQUEST_SIZE - DATA_OFFSET;
    }
    else
    {
        Request->Item.WnodeHeader.Flags = WNODE_FLAG_SINGLE_ITEM;
        if (IoControlCode == RUN_METHOD)
            Request->Item.WnodeHeader.Flags = WNODE_FLAG_METHOD_ITEM;
        Request->Item.DataBlockOffset = DATA_OFFSET;
        Request->Item.SizeDataItem = REQUEST_SIZE - DATA_OFFSET;
    }

    Counted = (PUSHORT)((PUCHAR)Request + NAME_OFFSET);
    *Counted = NameLength;
    CopyMemory(Counted + 1, Name, NameLength);
}

static
void
Test_Request(
    _In_ ULONG IoControlCode)
{
    BOOL IsItem = (IoControlCode == WRITE_ITEM) || (IoControlCode == RUN_METHOD);
    BOOL HasOutput = (IoControlCode == READ_INSTANCE) || (IoControlCode == RUN_METHOD);
    BOOL HasInputData = (IoControlCode != READ_INSTANCE);
    ULONG NotFound = IsItem ? ERROR_WMI_ITEMID_NOT_FOUND : ERROR_WMI_INSTANCE_NOT_FOUND;
    ULONG HeaderSize = IsItem ? 0x44 : 0x40;
    PULONG DataOffset, DataSize;
    WMI_REQUEST Request;
    PUSHORT Name;

    DataOffset = IsItem ? &Request.Item.DataBlockOffset : &Request.Instance.DataBlockOffset;
    DataSize = IsItem ? &Request.Item.SizeDataItem : &Request.Instance.SizeDataBlock;
    Name = (PUSHORT)((PUCHAR)&Request + NAME_OFFSET);

    winetest_push_context("IOCTL 0x%lx", IoControlCode);

    InitRequest(IoControlCode, &Request);
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), NotFound);

    /* The sizes */
    ok_long(SendRequest(IoControlCode, &Request, 0, REQUEST_SIZE), ERROR_GEN_FAILURE);
    ok_long(SendRequest(IoControlCode, &Request, HeaderSize - 4, REQUEST_SIZE), ERROR_GEN_FAILURE);
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE - 8, REQUEST_SIZE),
            ERROR_GEN_FAILURE);
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, 0),
            HasOutput ? ERROR_GEN_FAILURE : NotFound);
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, DATA_OFFSET - 1),
            HasOutput ? ERROR_GEN_FAILURE : NotFound);
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, DATA_OFFSET), NotFound);

    /* The flags */
    Request.Instance.WnodeHeader.Flags |= WNODE_FLAG_STATIC_INSTANCE_NAMES;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), NotFound);
    Request.Instance.WnodeHeader.Flags |= WNODE_FLAG_ALL_DATA;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);
    Request.Instance.WnodeHeader.Flags = 0;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);

    /* The name */
    InitRequest(IoControlCode, &Request);
    Request.Instance.OffsetInstanceName = HeaderSize - 4;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);
    Request.Instance.OffsetInstanceName = NAME_OFFSET + 1;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);
    Request.Instance.OffsetInstanceName = REQUEST_SIZE;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);
    Request.Instance.OffsetInstanceName = 0xfffffffe;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);
    Request.Instance.OffsetInstanceName = NAME_OFFSET;
    *Name = 0xffff;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);
    *Name = DATA_OFFSET - NAME_OFFSET;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);

    /* The data */
    InitRequest(IoControlCode, &Request);
    *DataOffset = DATA_OFFSET + 4;
    *DataSize = 4;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);
    *DataOffset = HeaderSize & ~7;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_GEN_FAILURE);
    *DataOffset = DATA_OFFSET;
    *DataSize = REQUEST_SIZE - DATA_OFFSET + 1;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE),
            HasInputData ? ERROR_GEN_FAILURE : NotFound);
    *DataSize = 0xffffffff;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE),
            HasInputData ? ERROR_GEN_FAILURE : NotFound);
    *DataSize = 0;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), NotFound);
    *DataOffset = 0;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE),
            HasOutput ? ERROR_GEN_FAILURE : NotFound);

    /* The handle */
    InitRequest(IoControlCode, &Request);
    Request.Instance.WnodeHeader.KernelHandle = NULL;
    ok_long(SendRequest(IoControlCode, &Request, REQUEST_SIZE, REQUEST_SIZE), ERROR_INVALID_HANDLE);

    winetest_pop_context();
}

START_TEST(WmiDevice)
{
    ULONG Error;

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

    Error = WmiOpenBlock(&SMBiosGuid, WMIGUID_QUERY | WMIGUID_SET | WMIGUID_EXECUTE, &Block);
    if (Error == ERROR_SUCCESS)
    {
        Test_Request(READ_INSTANCE);
        Test_Request(WRITE_INSTANCE);
        Test_Request(WRITE_ITEM);
        Test_Request(RUN_METHOD);
        WmiCloseBlock(Block);
    }
    else
    {
        skip("Cannot open the SMBIOS data block: %lu\n", Error);
    }

    CloseHandle(Device);
}

/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test for large registry values and for NtSaveKeyEx formats
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <winreg.h>

/* The most data a single cell of a big value holds */
#define BIG_CHUNK_SIZE  16344

#define SOURCE_KEY  L"\\Registry\\Machine\\SOFTWARE\\ntdll-apitest-NtSaveKeyEx"
#define MOUNT_KEY   L"\\Registry\\Machine\\ntdll-apitest-NtSaveKeyEx"

static const ULONG ValueSizes[] =
{
    0, 1, 4, 5, 100,
    BIG_CHUNK_SIZE - 1, BIG_CHUNK_SIZE, BIG_CHUNK_SIZE + 1,
    2 * BIG_CHUNK_SIZE, 2 * BIG_CHUNK_SIZE + 1, 100000
};

static UCHAR DataBuffer[100000];
static UCHAR QueryBuffer[FIELD_OFFSET(KEY_VALUE_PARTIAL_INFORMATION, Data) + sizeof(DataBuffer)];

static
VOID
FillData(
    _In_ ULONG Seed)
{
    ULONG i;

    for (i = 0; i < sizeof(DataBuffer); i++)
        DataBuffer[i] = (UCHAR)(i * 7 + (i >> 8) + Seed);
}

static
NTSTATUS
CreateTestKey(
    _In_opt_ HANDLE RootKey,
    _In_ PCWSTR Name,
    _In_ ULONG CreateOptions,
    _Out_ PHANDLE KeyHandle)
{
    UNICODE_STRING KeyName;
    OBJECT_ATTRIBUTES ObjectAttributes;

    RtlInitUnicodeString(&KeyName, Name);
    InitializeObjectAttributes(&ObjectAttributes, &KeyName, OBJ_CASE_INSENSITIVE, RootKey, NULL);
    return NtCreateKey(KeyHandle, KEY_ALL_ACCESS, &ObjectAttributes, 0, NULL, CreateOptions, NULL);
}

static
VOID
CheckValue(
    _In_ HANDLE KeyHandle,
    _In_ PUNICODE_STRING ValueName,
    _In_ ULONG Size)
{
    PKEY_VALUE_PARTIAL_INFORMATION Info = (PKEY_VALUE_PARTIAL_INFORMATION)QueryBuffer;
    ULONG ResultLength;
    NTSTATUS Status;

    RtlZeroMemory(QueryBuffer, sizeof(QueryBuffer));
    Status = NtQueryValueKey(KeyHandle,
                             ValueName,
                             KeyValuePartialInformation,
                             Info,
                             sizeof(QueryBuffer),
                             &ResultLength);
    ok_ntstatus(Status, STATUS_SUCCESS);
    if (!NT_SUCCESS(Status))
        return;

    ok_eq_ulong(Info->DataLength, Size);
    ok_eq_ulong(Info->Type, (ULONG)REG_BINARY);
    ok(RtlEqualMemory(Info->Data, DataBuffer, Size), "Wrong data for size %lu\n", Size);
}

/* Replaces a value of every size with one of every other size */
static
VOID
TestSizeChanges(
    _In_ HANDLE KeyHandle)
{
    UNICODE_STRING ValueName = RTL_CONSTANT_STRING(L"Changing");
    NTSTATUS Status;
    ULONG i, j;

    for (i = 0; i < RTL_NUMBER_OF(ValueSizes); i++)
    {
        for (j = 0; j < RTL_NUMBER_OF(ValueSizes); j++)
        {
            FillData(i);
            Status = NtSetValueKey(KeyHandle, &ValueName, 0, REG_BINARY, DataBuffer, ValueSizes[i]);
            ok_ntstatus(Status, STATUS_SUCCESS);

            FillData(j + 50);
            Status = NtSetValueKey(KeyHandle, &ValueName, 0, REG_BINARY, DataBuffer, ValueSizes[j]);
            ok_ntstatus(Status, STATUS_SUCCESS);
            CheckValue(KeyHandle, &ValueName, ValueSizes[j]);

            Status = NtDeleteValueKey(KeyHandle, &ValueName);
            ok_ntstatus(Status, STATUS_SUCCESS);
        }
    }
}

static
VOID
TestFormat(
    _In_ HANDLE SourceKey,
    _In_ ULONG Format,
    _In_ ULONG ExpectedMinor)
{
    WCHAR TempPath[MAX_PATH], FilePath[MAX_PATH], LogPath[MAX_PATH + 4];
    WCHAR NameBuffer[16];
    UNICODE_STRING FileName, KeyName, ValueName;
    OBJECT_ATTRIBUTES KeyAttributes, FileAttributes;
    HANDLE FileHandle, KeyHandle, SubKey;
    ULONG Header[6];
    DWORD BytesRead;
    NTSTATUS Status;
    ULONG i;

    if (!GetTempPathW(RTL_NUMBER_OF(TempPath), TempPath) ||
        !GetTempFileNameW(TempPath, L"reg", 0, FilePath))
    {
        skip("No temporary file, error %lu\n", GetLastError());
        return;
    }
    StringCbPrintfW(LogPath, sizeof(LogPath), L"%s.LOG", FilePath);

    FileHandle = CreateFileW(FilePath, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(FileHandle != INVALID_HANDLE_VALUE, "CreateFileW failed with %lu\n", GetLastError());
    if (FileHandle == INVALID_HANDLE_VALUE)
        return;

    Status = NtSaveKeyEx(SourceKey, FileHandle, Format);
    ok_ntstatus(Status, STATUS_SUCCESS);

    /* The major and minor version are at offsets 20 and 24 of the file */
    SetFilePointer(FileHandle, 4, NULL, FILE_BEGIN);
    ok(ReadFile(FileHandle, Header, sizeof(Header), &BytesRead, NULL) && BytesRead == sizeof(Header),
       "Can't read the header\n");
    ok_eq_ulong(Header[4], 1UL);
    if (ExpectedMinor != 0)
        ok_eq_ulong(Header[5], ExpectedMinor);
    CloseHandle(FileHandle);

    if (!RtlDosPathNameToNtPathName_U(FilePath, &FileName, NULL, NULL))
    {
        skip("No NT path\n");
        goto Delete;
    }

    RtlInitUnicodeString(&KeyName, MOUNT_KEY);
    InitializeObjectAttributes(&KeyAttributes, &KeyName, OBJ_CASE_INSENSITIVE, NULL, NULL);
    InitializeObjectAttributes(&FileAttributes, &FileName, OBJ_CASE_INSENSITIVE, NULL, NULL);
    Status = NtLoadKey(&KeyAttributes, &FileAttributes);
    ok_ntstatus(Status, STATUS_SUCCESS);
    RtlFreeUnicodeString(&FileName);
    if (!NT_SUCCESS(Status))
        goto Delete;

    Status = NtOpenKey(&KeyHandle, KEY_READ, &KeyAttributes);
    ok_ntstatus(Status, STATUS_SUCCESS);
    if (NT_SUCCESS(Status))
    {
        FillData(0);
        for (i = 0; i < RTL_NUMBER_OF(ValueSizes); i++)
        {
            StringCbPrintfW(NameBuffer, sizeof(NameBuffer), L"Value%lu", i);
            RtlInitUnicodeString(&ValueName, NameBuffer);
            CheckValue(KeyHandle, &ValueName, ValueSizes[i]);
        }

        RtlInitUnicodeString(&ValueName, L"Stable");
        InitializeObjectAttributes(&FileAttributes, &ValueName, OBJ_CASE_INSENSITIVE, KeyHandle, NULL);
        Status = NtOpenKey(&SubKey, KEY_READ, &FileAttributes);
        ok_ntstatus(Status, STATUS_SUCCESS);
        if (NT_SUCCESS(Status))
            NtClose(SubKey);

        /* Only stable keys are saved */
        RtlInitUnicodeString(&ValueName, L"Volatile");
        Status = NtOpenKey(&SubKey, KEY_READ, &FileAttributes);
        ok_ntstatus(Status, STATUS_OBJECT_NAME_NOT_FOUND);
        if (NT_SUCCESS(Status))
            NtClose(SubKey);

        NtClose(KeyHandle);
    }

    Status = NtUnloadKey(&KeyAttributes);
    ok_ntstatus(Status, STATUS_SUCCESS);

Delete:
    DeleteFileW(FilePath);
    DeleteFileW(LogPath);
}

START_TEST(NtSaveKeyEx)
{
    HANDLE KeyHandle, StableKey = NULL, VolatileKey = NULL;
    BOOLEAN OldBackup, OldRestore, Dummy;
    UNICODE_STRING ValueName;
    WCHAR NameBuffer[16];
    NTSTATUS Status;
    ULONG i;

    Status = CreateTestKey(NULL, SOURCE_KEY, REG_OPTION_NON_VOLATILE, &KeyHandle);
    if (!NT_SUCCESS(Status))
    {
        skip("Can't create the test key, status 0x%08lx\n", Status);
        return;
    }

    TestSizeChanges(KeyHandle);

    FillData(0);
    for (i = 0; i < RTL_NUMBER_OF(ValueSizes); i++)
    {
        StringCbPrintfW(NameBuffer, sizeof(NameBuffer), L"Value%lu", i);
        RtlInitUnicodeString(&ValueName, NameBuffer);
        Status = NtSetValueKey(KeyHandle, &ValueName, 0, REG_BINARY, DataBuffer, ValueSizes[i]);
        ok_ntstatus(Status, STATUS_SUCCESS);
    }

    Status = CreateTestKey(KeyHandle, L"Stable", REG_OPTION_NON_VOLATILE, &StableKey);
    ok_ntstatus(Status, STATUS_SUCCESS);
    Status = CreateTestKey(KeyHandle, L"Volatile", REG_OPTION_VOLATILE, &VolatileKey);
    ok_ntstatus(Status, STATUS_SUCCESS);

    Status = RtlAdjustPrivilege(SE_BACKUP_PRIVILEGE, TRUE, FALSE, &OldBackup);
    if (!NT_SUCCESS(Status))
    {
        skip("No backup privilege, status 0x%08lx\n", Status);
        goto Cleanup;
    }

    Status = RtlAdjustPrivilege(SE_RESTORE_PRIVILEGE, TRUE, FALSE, &OldRestore);
    if (NT_SUCCESS(Status))
    {
        TestFormat(KeyHandle, REG_STANDARD_FORMAT, 3);
        TestFormat(KeyHandle, REG_LATEST_FORMAT, 5);
        /* The version of the source hive depends on the system */
        TestFormat(KeyHandle, REG_NO_COMPRESSION, 0);
        RtlAdjustPrivilege(SE_RESTORE_PRIVILEGE, OldRestore, FALSE, &Dummy);
    }
    else
    {
        skip("No restore privilege, status 0x%08lx\n", Status);
    }

    RtlAdjustPrivilege(SE_BACKUP_PRIVILEGE, OldBackup, FALSE, &Dummy);

Cleanup:
    if (VolatileKey)
    {
        NtDeleteKey(VolatileKey);
        NtClose(VolatileKey);
    }
    if (StableKey)
    {
        NtDeleteKey(StableKey);
        NtClose(StableKey);
    }
    NtDeleteKey(KeyHandle);
    NtClose(KeyHandle);
}

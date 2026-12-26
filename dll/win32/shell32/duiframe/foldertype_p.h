/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Shared folder type registry access
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include <atlsimpcoll.h>
#include <strsafe.h>
#include "foldertype.h"

static const WCHAR FolderTypesPath[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FolderTypes";

HRESULT
ReadFolderString(
    _In_ HKEY Key,
    _In_ PCWSTR Name,
    _Outptr_ PWSTR *Value);

DWORD
ReadFolderNumber(
    _In_ HKEY Key,
    _In_ PCWSTR Name,
    _In_ DWORD Default);

HRESULT
ReadFolderGuid(
    _In_ HKEY Key,
    _In_ PCWSTR Name,
    _Out_ GUID *Value);

HRESULT
WriteFolderGuid(
    _In_ HKEY Key,
    _In_ PCWSTR Name,
    _In_ REFGUID Value);

HRESULT
CreateTopView(
    _In_ const SHELLVIEWKEY &Key,
    _In_ REFGUID Owner,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result);

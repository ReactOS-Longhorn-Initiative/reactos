/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Property stores for shell items and selections
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

HRESULT
SHELL_OpenItemStore(
    _In_ PCIDLIST_ABSOLUTE Pidl,
    _In_opt_ IShellFolder *Parent,
    _In_ GETPROPERTYSTOREFLAGS Flags,
    _In_opt_ IUnknown *CreateObject,
    _In_reads_opt_(Count) const PROPERTYKEY *Keys,
    _In_ UINT Count,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result);

HRESULT
SHELL_OpenArrayStore(
    _In_ IShellItemArray *Items,
    _In_ GETPROPERTYSTOREFLAGS Flags,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result);

bool
SHELL_IsPropertyListKey(
    _In_ REFPROPERTYKEY Key);

HRESULT
SHELL_ReadPropertyList(
    _In_ PCIDLIST_ABSOLUTE Pidl,
    _In_ REFPROPERTYKEY Key,
    _Out_ PROPVARIANT *Value);

HRESULT
SHELL_GetItemPropertyList(
    _In_ IShellItem2 *Item,
    _In_ REFPROPERTYKEY Key,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result);

HRESULT
SHELL_GetArrayPropertyList(
    _In_ IShellItemArray *Items,
    _In_ REFPROPERTYKEY Key,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result);

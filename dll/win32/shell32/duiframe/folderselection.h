/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Resolve folder templates for the browser and the frame inspector
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "foldertype.h"

inline HRESULT
ReadViewValue(
    _In_opt_ IPropertyBag *Bag,
    _In_ PCWSTR Name,
    _Out_writes_(Count) PWSTR Text,
    _In_ UINT Count)
{
    if (!Bag)
        return E_FAIL;
    CComVariant Value;
    V_VT(&Value) = VT_BSTR;
    HRESULT hr = Bag->Read(Name, &Value, NULL);
    if (FAILED(hr))
        return hr;
    if (V_VT(&Value) != VT_BSTR || !V_BSTR(&Value))
        return E_FAIL;
    return StringCchCopyW(Text, Count, V_BSTR(&Value));
}

inline GUID
ResolveFolderType(
    _In_ PCWSTR Path,
    _In_opt_ IPropertyBag *Bag,
    _In_ decltype(&SHGetFolderTypeFromCanonicalName) GetType)
{
    WCHAR Name[MAX_PATH], Ini[MAX_PATH];
    GUID Type;
    if (SUCCEEDED(ReadViewValue(Bag, L"FolderType", Name, _countof(Name))) &&
        SUCCEEDED(GetType(Name, &Type)))
        return Type;
    if (!PathIsRootW(Path) && PathCombineW(Ini, Path, L"desktop.ini") &&
        GetPrivateProfileStringW(L"ViewState", L"FolderType", NULL, Name, _countof(Name), Ini) &&
        SUCCEEDED(GetType(Name, &Type)))
        return Type;
    if (SUCCEEDED(ReadViewValue(Bag, L"SniffedFolderType", Name, _countof(Name))) &&
        SUCCEEDED(GetType(Name, &Type)))
        return Type;

    static const struct
    {
        const GUID *Id;
        PCWSTR Name;
    } Known[] =
    {
        { &FOLDERID_Documents, L"Documents" },
        { &FOLDERID_Pictures, L"Pictures" },
        { &FOLDERID_Music, L"Music" },
        { &FOLDERID_Videos, L"Videos" },
        { &FOLDERID_Downloads, L"Downloads" }
    };
    for (const auto &Entry : Known)
    {
        CComHeapPtr<WCHAR> Directory;
        if (SUCCEEDED(SHGetKnownFolderPath(*Entry.Id, KF_FLAG_DONT_VERIFY, NULL, &Directory)) &&
            !StrCmpIW(Path, Directory) && SUCCEEDED(GetType(Entry.Name, &Type)))
            return Type;
    }
    return FOLDERTYPEID_Generic;
}

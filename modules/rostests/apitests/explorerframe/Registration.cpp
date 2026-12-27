/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests how the explorerframe classes are registered
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static
void
Test_Class(
    _In_ const EF_CLASS *Class)
{
    WCHAR KeyName[128], ClsidText[40], Value[MAX_PATH], Expanded[MAX_PATH], Expected[MAX_PATH];
    DWORD Type = 0, Size;
    LSTATUS Status;
    HKEY Key;

    StringFromGUID2(Class->Clsid, ClsidText, ARRAYSIZE(ClsidText));
    wsprintfW(KeyName, L"CLSID\\%s\\InProcServer32", ClsidText);
    Status = RegOpenKeyExW(HKEY_CLASSES_ROOT, KeyName, 0, KEY_READ, &Key);
    if (Status && EfLater && (Class->Flags & (EFC_LATER_REMOVED | EFC_LATER_NOTIMPL)))
        return;

    ok(Status == ERROR_SUCCESS, "The class is not registered, error %ld\n", Status);
    if (Status)
        return;

    Size = sizeof(Value);
    Value[0] = UNICODE_NULL;
    ok_int(RegQueryValueExW(Key, NULL, NULL, &Type, (BYTE *)Value, &Size), ERROR_SUCCESS);
    ok_int(Type, REG_EXPAND_SZ);
    ExpandEnvironmentStringsW(Value, Expanded, ARRAYSIZE(Expanded));
    ExpandEnvironmentStringsW(L"%SystemRoot%\\system32\\ExplorerFrame.dll", Expected,
                              ARRAYSIZE(Expected));
    ok(!_wcsicmp(Expanded, Expected), "The server is %S\n", Expanded);

    Size = sizeof(Value);
    Value[0] = UNICODE_NULL;
    ok_int(RegQueryValueExW(Key, L"ThreadingModel", NULL, &Type, (BYTE *)Value, &Size),
           ERROR_SUCCESS);
    ok_wstr(Value, (Class->Flags & EFC_THREADING_BOTH) ? L"Both" : L"Apartment");
    RegCloseKey(Key);

    if (Class->Flags & EFC_SELF_REFERENCE)
        return;

    IUnknown *Object = NULL;
    HRESULT Result = CoCreateInstance(Class->Clsid, NULL, CLSCTX_INPROC_SERVER, IID_IUnknown,
                                      (void **)&Object);
    if (EfLater && (Class->Flags & (EFC_LATER_REMOVED | EFC_LATER_NOTIMPL)))
        ok(FAILED(Result), "The class came back\n");
    else
        ok_hr(Result, S_OK);
    EfRelease(Object);
}

START_TEST(Registration)
{
    if (!EfStart())
        return;

    if (!EfIsSystemDll)
    {
        skip("Only the system DLL is registered\n");
        return;
    }

    for (UINT i = 0; i < EfClassCount; i++)
    {
        winetest_push_context("%s", EfClasses[i].Name);
        Test_Class(&EfClasses[i]);
        winetest_pop_context();
    }
}

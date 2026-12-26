/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Window property storage and enumeration
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "shelltest.h"
#include <shellutils.h>
#include <propsys.h>
#include <initguid.h>
#include <propkey.h>

typedef HRESULT (WINAPI *GETWINDOWSTORE)(HWND, REFIID, void**);

static void
CheckWindowProperties(
    _In_ GETWINDOWSTORE GetStore,
    _In_ HWND Window,
    _In_ HWND Other)
{
    CComPtr<IPropertyStore> Writer, Reader, Separate;
    HRESULT hr = GetStore(Window, IID_PPV_ARG(IPropertyStore, &Writer));
    ok_hex(hr, S_OK);
    hr = GetStore(Window, IID_PPV_ARG(IPropertyStore, &Reader));
    ok_hex(hr, S_OK);
    hr = GetStore(Other, IID_PPV_ARG(IPropertyStore, &Separate));
    ok_hex(hr, S_OK);
    if (!Writer || !Reader || !Separate)
        return;

    void *Result = (void*)1;
    ok_hex(GetStore(Window, IID_IShellItem, &Result), E_NOINTERFACE);
    ok_ptr(Result, NULL);

    PROPVARIANT Value = {}, Read = {};
    ok_hex(Reader->GetValue(PKEY_AppUserModel_ID, &Read), S_OK);
    ok_int(Read.vt, VT_EMPTY);
    PropVariantClear(&Read);

    WCHAR AppId[] = L"ReactOS.WindowStore.First";
    Value.vt = VT_LPWSTR;
    Value.pwszVal = AppId;
    ok_hex(Writer->SetValue(PKEY_AppUserModel_ID, Value), S_OK);
    AppId[0] = L'X';
    ok_hex(Reader->GetValue(PKEY_AppUserModel_ID, &Read), S_OK);
    ok_int(Read.vt, VT_LPWSTR);
    if (Read.vt == VT_LPWSTR)
        ok_wstr(Read.pwszVal, L"ReactOS.WindowStore.First");
    PropVariantClear(&Read);

    ok_hex(Separate->GetValue(PKEY_AppUserModel_ID, &Read), S_OK);
    ok_int(Read.vt, VT_EMPTY);
    PropVariantClear(&Read);

    WCHAR NextId[] = L"ReactOS.WindowStore.Second";
    Value.pwszVal = NextId;
    ok_hex(Writer->SetValue(PKEY_AppUserModel_ID, Value), S_OK);
    ok_hex(Reader->GetValue(PKEY_AppUserModel_ID, &Read), S_OK);
    if (Read.vt == VT_LPWSTR)
        ok_wstr(Read.pwszVal, NextId);
    PropVariantClear(&Read);

    Value.vt = VT_BOOL;
    Value.boolVal = VARIANT_TRUE;
    ok_hex(Writer->SetValue(PKEY_AppUserModel_PreventPinning, Value), S_OK);
    ok_hex(Writer->Commit(), S_OK);
    ok_hex(Reader->GetValue(PKEY_AppUserModel_PreventPinning, &Read), S_OK);
    ok_int(Read.vt, VT_BOOL);
    ok_int(Read.boolVal, VARIANT_TRUE);
    PropVariantClear(&Read);

    DWORD Count = 0;
    PROPERTYKEY Key = {};
    ok_hex(Reader->GetCount(&Count), S_OK);
    ok_int(Count, 2);
    ok_hex(Reader->GetAt(Count, &Key), E_INVALIDARG);
    BOOL FoundId = FALSE, FoundFlag = FALSE;
    for (DWORD Index = 0; Index < Count; ++Index)
    {
        ok_hex(Reader->GetAt(Index, &Key), S_OK);
        FoundId |= IsEqualPropertyKey(Key, PKEY_AppUserModel_ID);
        FoundFlag |= IsEqualPropertyKey(Key, PKEY_AppUserModel_PreventPinning);
    }
    ok(FoundId && FoundFlag, "Missing window properties\n");

    Writer.Release();
    ok_hex(GetStore(Window, IID_PPV_ARG(IPropertyStore, &Writer)), S_OK);
    if (!Writer)
        return;

    Value.vt = VT_EMPTY;
    ok_hex(Writer->SetValue(PKEY_AppUserModel_ID, Value), S_OK);
    ok_hex(Reader->GetValue(PKEY_AppUserModel_ID, &Read), S_OK);
    ok_int(Read.vt, VT_EMPTY);
    PropVariantClear(&Read);
    ok_hex(Writer->GetCount(&Count), S_OK);
    ok_int(Count, 1);
    ok_hex(Writer->SetValue(PKEY_AppUserModel_PreventPinning, Value), S_OK);
}

START_TEST(SHGetPropertyStoreForWindow)
{
    auto GetStore = (GETWINDOWSTORE)GetProcAddress(GetModuleHandleW(L"shell32.dll"),
                                                   "SHGetPropertyStoreForWindow");
    if (!GetStore)
    {
        skip("SHGetPropertyStoreForWindow is unavailable\n");
        return;
    }

    HRESULT hr = CoInitialize(NULL);
    ok(SUCCEEDED(hr), "CoInitialize failed: %lx\n", hr);
    if (FAILED(hr))
        return;

    CComPtr<IPropertyStore> Store;
    ok_hex(GetStore(NULL, IID_PPV_ARG(IPropertyStore, &Store)), E_INVALIDARG);
    HWND Window = CreateWindowW(L"STATIC", NULL, WS_POPUP, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
    HWND Other = CreateWindowW(L"STATIC", NULL, WS_POPUP, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
    ok(Window && Other, "Failed to create test windows\n");
    if (Window && Other)
        CheckWindowProperties(GetStore, Window, Other);
    if (Other)
        DestroyWindow(Other);
    if (Window)
        DestroyWindow(Window);
    CoUninitialize();
}

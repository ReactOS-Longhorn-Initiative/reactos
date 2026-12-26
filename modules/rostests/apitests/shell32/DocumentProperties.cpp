/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Document summary properties and selection edits
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "shelltest.h"
#include <shellutils.h>
#include <strsafe.h>
#include <initguid.h>
#include <propkey.h>

static HRESULT
CreateDocument(
    _In_ PCWSTR Path,
    _In_ PCWSTR Title)
{
    CComPtr<IStorage> Storage;
    HRESULT hr = StgCreateDocfile(Path, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &Storage);
    if (FAILED(hr))
        return hr;

    CComPtr<IPropertySetStorage> Sets;
    hr = Storage->QueryInterface(IID_PPV_ARG(IPropertySetStorage, &Sets));
    if (FAILED(hr))
        return hr;

    CComPtr<IPropertyStorage> Summary;
    hr = Sets->Create(FMTID_SummaryInformation, NULL, PROPSETFLAG_DEFAULT,
                      STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, &Summary);
    if (FAILED(hr))
        return hr;

    PROPSPEC Spec = {};
    Spec.ulKind = PRSPEC_PROPID;
    Spec.propid = PIDSI_TITLE;
    PROPVARIANT Value = {};
    Value.vt = VT_LPWSTR;
    Value.pwszVal = const_cast<PWSTR>(Title);
    hr = Summary->WriteMultiple(1, &Spec, &Value, PID_FIRST_USABLE);
    return SUCCEEDED(hr) ? Summary->Commit(STGC_DEFAULT) : hr;
}

static void
CheckTitle(
    _In_ IShellItem2 *Item,
    _In_ PCWSTR Expected)
{
    CComHeapPtr<WCHAR> Text;
    HRESULT hr = Item->GetString(PKEY_Title, &Text);
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
        ok(Text && !lstrcmpW(Text, Expected), "Expected %ls, got %ls\n", Expected, static_cast<PWSTR>(Text));
}

static void
TestDocuments(
    _In_ PCWSTR First,
    _In_ PCWSTR Second)
{
    CComPtr<IShellItem2> Item;
    HRESULT hr = SHCreateItemFromParsingName(First, NULL, IID_PPV_ARG(IShellItem2, &Item));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    CheckTitle(Item, L"First");
    CComPtr<IPropertyStore> Store;
    hr = Item->GetPropertyStore(GPS_BESTEFFORT, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    CComPtr<IPropertyStoreCapabilities> Caps;
    hr = Store->QueryInterface(IID_PPV_ARG(IPropertyStoreCapabilities, &Caps));
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        ok_hr(Caps->IsPropertyWritable(PKEY_Title), S_OK);
        ok_hr(Caps->IsPropertyWritable(PKEY_Comment), S_OK);
        Caps.Release();
    }
    Store.Release();

    WCHAR Title[] = L"New \x03a9 title";
    PROPVARIANT Value = {};
    Value.vt = VT_LPWSTR;
    Value.pwszVal = Title;
    hr = Item->GetPropertyStore(GPS_READWRITE, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    ok_hr(Store->SetValue(PKEY_Title, Value), S_OK);
    Store.Release();
    CheckTitle(Item, L"First");

    CComHeapPtr<ITEMIDLIST> A(ILCreateFromPathW(First)), B(ILCreateFromPathW(Second));
    PCIDLIST_ABSOLUTE Pidls[] = { A, B };
    CComPtr<IShellItemArray> Items;
    hr = SHCreateShellItemArrayFromIDLists(_countof(Pidls), Pidls, &Items);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = Items->GetPropertyStore(GPS_BESTEFFORT, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    PROPVARIANT Mixed = {};
    ok_hr(Store->GetValue(PKEY_Title, &Mixed), S_OK);
    ok_int(Mixed.vt, VT_ERROR);
    if (Mixed.vt == VT_ERROR)
        ok_hr(Mixed.scode, DISP_E_NOTACOLLECTION);
    PropVariantClear(&Mixed);
    Store.Release();

    hr = Items->GetPropertyStore(GPS_READWRITE, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    ok_hr(Store->SetValue(PKEY_Title, Value), STG_E_ACCESSDENIED);
    ok_hr(Store->Commit(), STG_E_ACCESSDENIED);
    Store.Release();
    CheckTitle(Item, L"First");

    hr = Item->GetPropertyStore(GPS_READWRITE, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    ok_hr(Store->SetValue(PKEY_Title, Value), S_OK);
    WCHAR Comment[] = L"Notes";
    Value.pwszVal = Comment;
    ok_hr(Store->SetValue(PKEY_Comment, Value), S_OK);
    WCHAR Subject[] = L"Project";
    Value.pwszVal = Subject;
    ok_hr(Store->SetValue(PKEY_Subject, Value), S_OK);
    ok_hr(Store->Commit(), S_OK);
    Store.Release();
    Item.Release();
    hr = SHCreateItemFromParsingName(First, NULL, IID_PPV_ARG(IShellItem2, &Item));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    CheckTitle(Item, Title);

    CComHeapPtr<WCHAR> Notes, Topic;
    ok_hr(Item->GetString(PKEY_Comment, &Notes), S_OK);
    ok(Notes && !lstrcmpW(Notes, Comment), "Comment did not persist\n");
    ok_hr(Item->GetString(PKEY_Subject, &Topic), S_OK);
    ok(Topic && !lstrcmpW(Topic, Subject), "Subject did not persist\n");

    hr = Item->GetPropertyStore(GPS_READWRITE, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    PROPVARIANT Empty = {};
    ok_hr(Store->SetValue(PKEY_Comment, Empty), S_OK);
    ok_hr(Store->Commit(), S_OK);
    Store.Release();
    ok_hr(Item->GetProperty(PKEY_Comment, &Empty), S_OK);
    ok_int(Empty.vt, VT_EMPTY);
    PropVariantClear(&Empty);
    CheckTitle(Item, Title);
}

START_TEST(DocumentProperties)
{
    CCoInit Init;
    WCHAR Directory[MAX_PATH], First[MAX_PATH], Second[MAX_PATH];
    DWORD Length = GetTempPathW(_countof(Directory), Directory);
    if (!Length || Length >= _countof(Directory) ||
        FAILED(StringCchPrintfW(First, _countof(First), L"%sFirst-%lu.doc", Directory, GetCurrentProcessId())) ||
        FAILED(StringCchPrintfW(Second, _countof(Second), L"%sSecond-%lu.doc", Directory, GetCurrentProcessId())))
    {
        skip("No temporary path\n");
        return;
    }

    HRESULT hr = CreateDocument(First, L"First");
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = CreateDocument(Second, L"Second");
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        TestDocuments(First, Second);
        ok(DeleteFileW(Second), "Second document is still open\n");
    }
    ok(DeleteFileW(First), "First document is still open\n");
}

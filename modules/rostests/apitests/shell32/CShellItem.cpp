/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     License: MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for IShellItem
 * COPYRIGHT:   Copyright 2026 Whindmar Saksit <whindsaks@proton.me>
 */

#include "shelltest.h"
#include <shellutils.h>
#include <ntquery.h> // PID_STG_*

static const PROPERTYKEY PKEY_DoesNotExist = { { 0x071ED77F,0x6DEE,0x4800,0x94,0xE7,0x1F,0xDD,0x89,0x6B,0x43,0x66 }, 42 };
static const PROPERTYKEY PKEY_Size = { PSGUID_STORAGE, PID_STG_SIZE };
static const PROPERTYKEY PKEY_DateModified = { PSGUID_STORAGE, PID_STG_WRITETIME };

static IShellItem* CreateItem(PCWSTR pszPath = NULL)
{
    WCHAR szPath[MAX_PATH];
    if (!pszPath)
    {
        pszPath = szPath;
        GetModuleFileName(NULL, szPath, _countof(szPath));
    }

    PIDLIST_ABSOLUTE pidl;
    HRESULT hr = SHParseDisplayName(pszPath, NULL, &pidl, 0, NULL);
    if (FAILED(hr))
        return NULL;
    IShellItem *pSI;
    hr = SHCreateShellItem(NULL, NULL, pidl, &pSI);
    ILFree(pidl);
    return SUCCEEDED(hr) ? pSI : NULL;
}

static IShellItem2* CreateItem2(PCWSTR pszPath = NULL)
{
    IShellItem2 *pSI2;
    CComPtr<IShellItem> pSI;
    pSI.Attach(CreateItem(pszPath));
    HRESULT hr = pSI ? pSI->QueryInterface(IID_IShellItem2, (void**)&pSI2) : E_FAIL;
    return SUCCEEDED(hr) ? pSI2 : NULL;
}

static void TestInterfaces()
{
    HRESULT hr;
    CComPtr<IShellItem> pItem;
    pItem.Attach(CreateItem());
    if (!pItem)
    {
        skip("Unable to create IShellItem\n");
        return;
    }

#if 0 // Not sure when this exact change happened, don't test until it can be nailed down
    CComPtr<IPersist> pPersist;
    hr = pItem->QueryInterface(IID_PPV_ARG(IPersist, &pPersist));
    if (LOBYTE(GetVersion()) >= 6 && !IsReactOS())
        ok_hr(hr, S_OK);
    else
        ok_hr(hr, E_NOINTERFACE); // Windows incorrectly forgets to support QI for IPersist
#endif

    CComPtr<IPersistIDList> pPIL;
    hr = pItem->QueryInterface(IID_PPV_ARG(IPersistIDList, &pPIL));
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr) && pPIL)
    {
        CLSID clsid = PKEY_DoesNotExist.fmtid;
        hr = pPIL->GetClassID(&clsid);
        ok(hr == S_OK && clsid == CLSID_ShellItem, "ClassID\n");

        hr = pPIL->SetIDList(NULL);
        ok(FAILED(hr), "Can't set a NULL item\n");
    }

    CComPtr<IParentAndItem> pPAI;
    hr = pItem->QueryInterface(IID_PPV_ARG(IParentAndItem, &pPAI));
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr) && pPAI)
    {
        hr = pPAI->GetParentAndItem(NULL, NULL, NULL);
        ok(SUCCEEDED(hr), "Asking for nothing is allowed\n");

        hr = pPAI->SetParentAndItem(NULL, NULL, NULL);
        ok_hr(hr, E_INVALIDARG);
    }

    // Windows does not check these pointers
    // ok(FAILED(hr = pItem->GetDisplayName(SIGDN_FILESYSPATH, NULL)), "NULL output\n");
    // ok(FAILED(hr = pItem->GetParent(NULL)), "NULL output\n");
    // ok(FAILED(hr = pItem->GetAttributes(0, NULL)), "NULL output\n");
    // ok(FAILED(hr = pItem->Compare(NULL, 0, NULL)), "NULL output\n");
}

static void TestGetAttributes()
{
    SFGAOF query, result;
    HRESULT hr;
    CComPtr<IShellItem> pItem;
    pItem.Attach(CreateItem());
    if (!pItem)
    {
        skip("Unable to create IShellItem\n");
        return;
    }

    query = SFGAO_FILESYSTEM;
    hr = pItem->GetAttributes(query, (result = ~query, &result));
    ok(hr == S_OK && query == result, "All matching is S_OK\n");

    query = SFGAO_FILESYSTEM | SFGAO_COMPRESSED | SFGAO_ENCRYPTED | SFGAO_GHOSTED;
    hr = pItem->GetAttributes(query, (result = ~query, &result));
    ok(hr == S_FALSE && (query & result) != 0 && query > result, "Some matching is S_FALSE\n");

    query = SFGAO_FOLDER | SFGAO_STREAM;
    hr = pItem->GetAttributes(query, (result = ~query, &result));
    ok(!(result & SFGAO_FILESYSTEM), "Filter away flags not in query\n");
}

static void TestShellItemPropSys()
{
    HRESULT hr;
    PROPVARIANT pv;
    WCHAR szPath[MAX_PATH];
    GetModuleFileName(NULL, szPath, _countof(szPath));
    WIN32_FIND_DATAW fd = {};
    FindClose(FindFirstFileW(szPath, &fd));

    CComPtr<IShellItem2> pItem;
    pItem.Attach(CreateItem2(szPath));
    if (!pItem)
    {
        if (LOBYTE(GetVersion()) >= 6)
            skip("Unable to create IShellItem2 from %ls\n", szPath);
        else
            skip("IShellItem2 not supported\n");
        return;
    }

    //ok_hr(pItem->GetInt32(PKEY_DoesNotExist, NULL), E_INVALIDARG); // Windows does not verify the pointer
    ok_hr(pItem->GetUInt32(PKEY_DoesNotExist, &pv.ulVal), HResultFromWin32(ERROR_NOT_FOUND));

    #define TestFailedDefVal(method, param, expected) \
    { \
        pv.uhVal.QuadPart = (expected), pv.ulVal = ~(UINT)(expected); \
        hr = pItem->method(PKEY_DoesNotExist, param); \
        ok(FAILED(hr) && pv.uhVal.QuadPart == (expected), #method " failure value\n"); \
    }
    TestFailedDefVal(GetUInt32, &pv.ulVal, 0);
    TestFailedDefVal(GetInt32, (int*)&pv.lVal, 0);
    TestFailedDefVal(GetUInt64, &pv.uhVal.QuadPart, 0);
    TestFailedDefVal(GetBool, (BOOL*)&pv.lVal, FALSE);
    TestFailedDefVal(GetFileTime, &pv.filetime, 0);
    TestFailedDefVal(GetString, &pv.pwszVal, 0);
    #undef TestFailedDefVal

    pv.lVal = -1;
    hr = pItem->GetUInt32(PKEY_Size, &pv.ulVal);
    ok(hr == S_OK && pv.ulVal == fd.nFileSizeLow && fd.nFileSizeLow, "Size UInt32\n");
    pv.lVal = -1;
    hr = pItem->GetInt32(PKEY_Size, (int*)&pv.lVal);
    ok(hr == S_OK && pv.ulVal == fd.nFileSizeLow && fd.nFileSizeLow, "Size Int32\n");
    pv.lVal = -1;
    hr = pItem->GetUInt64(PKEY_Size, &pv.uhVal.QuadPart);
    ok(hr == S_OK && pv.uhVal.LowPart == fd.nFileSizeLow && fd.nFileSizeLow, "Size UInt64\n");

    pv.lVal = -1;
    hr = pItem->GetFileTime(PKEY_DateModified, &pv.filetime);
    ok(hr == S_OK && pv.filetime.dwHighDateTime == fd.ftLastWriteTime.dwHighDateTime, "MDate\n"); // Only checking the high dword to avoid PIDL DOS time resolution
}

START_TEST(CShellItem)
{
    CCoInit ComInit;

    TestInterfaces();
    TestGetAttributes();
    TestShellItemPropSys();
}

static void
TestStore(
    _In_ IShellItem2 *Item,
    _In_ const WIN32_FILE_ATTRIBUTE_DATA *Data)
{
    const PROPERTYKEY Keys[] = { PKEY_Size, PKEY_DateModified };
    CComPtr<IPropertyStore> Store;
    HRESULT hr = Item->GetPropertyStoreForKeys(Keys, _countof(Keys), GPS_DEFAULT,
                                               IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    DWORD Count = 0;
    ok_hr(Store->GetCount(&Count), S_OK);
    ok(Count >= 2, "Only %lu keys\n", Count);
    BOOL Found = FALSE;
    for (DWORD i = 0; i < Count; ++i)
    {
        PROPERTYKEY Key;
        ok_hr(Store->GetAt(i, &Key), S_OK);
        if (IsEqualPropertyKey(Key, PKEY_Size))
            Found = TRUE;
    }
    ok(Found, "Size missing from enumerated properties\n");

    PROPVARIANT Value = {};
    ok_hr(Store->GetValue(PKEY_Size, &Value), S_OK);
    ok(Value.vt == VT_UI8 && Value.uhVal.LowPart == Data->nFileSizeLow &&
       Value.uhVal.HighPart == Data->nFileSizeHigh, "File size type %u\n", Value.vt);
    PropVariantClear(&Value);
    ok_hr(Store->GetValue(PKEY_DateModified, &Value), S_OK);
    ok(Value.vt == VT_FILETIME && !CompareFileTime(&Value.filetime, &Data->ftLastWriteTime),
       "Modification time type %u\n", Value.vt);
    PropVariantClear(&Value);

    hr = Store->GetValue(PKEY_DoesNotExist, &Value);
    ok_hr(hr, S_OK);
    ok_int(Value.vt, VT_EMPTY);
    PropVariantClear(&Value);
    Store.Release();

    hr = Item->BindToHandler(NULL, BHID_PropertyStore, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    Store.Release();

    hr = Item->GetPropertyStoreForKeys(NULL, 0, GPS_DEFAULT, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    Store.Release();
    hr = Item->GetPropertyStoreForKeys(Keys, 0, GPS_DEFAULT, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    Store.Release();
    hr = Item->GetPropertyStoreWithCreateObject(GPS_FASTPROPERTIESONLY, NULL, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (Store)
    {
        ok_hr(Store->GetValue(PKEY_Size, &Value), S_OK);
        ok(Value.vt == VT_UI8 && Value.uhVal.LowPart == Data->nFileSizeLow, "Fast size type %u\n", Value.vt);
        PropVariantClear(&Value);
        Store.Release();
    }

    hr = Item->GetPropertyStoreForKeys(Keys, 1, GPS_TEMPORARY, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, E_INVALIDARG);
    ok(!Store, "Unexpected keyed temporary store\n");
    Store.Release();

    hr = Item->GetPropertyStore(GPS_TEMPORARY, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    Value.vt = VT_UI4;
    Value.ulVal = 123;
    ok_hr(Store->SetValue(PKEY_DoesNotExist, Value), S_OK);
    Store.Release();
    PropVariantClear(&Value);
    hr = Item->GetPropertyStore(GPS_TEMPORARY, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        ok_hr(Store->GetValue(PKEY_DoesNotExist, &Value), S_OK);
        ok(Value.vt == VT_UI4 && Value.ulVal == 123, "Temporary value lost\n");
        PropVariantClear(&Value);
    }
}

static void
TestItemParent(
    _In_ IShellItem2 *Item,
    _In_ PCIDLIST_ABSOLUTE Pidl,
    _In_ PCWSTR Path)
{
    HMODULE Shell = GetModuleHandleW(L"shell32.dll");
    typedef HRESULT (WINAPI *CREATE_RELATIVE)(IShellItem *, PCWSTR, IBindCtx *, REFIID, void **);
    auto Relative = (CREATE_RELATIVE)GetProcAddress(Shell, "SHCreateItemFromRelativeName");
    auto WithParent = (decltype(&SHCreateItemWithParent))GetProcAddress(Shell, "SHCreateItemWithParent");
    if (!WithParent || !Relative)
    {
        skip("Shell item creation exports unavailable\n");
        return;
    }

    CComPtr<IParentAndItem> Pair;
    HRESULT hr = Item->QueryInterface(IID_PPV_ARG(IParentAndItem, &Pair));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    CComPtr<IShellFolder> Folder;
    CComHeapPtr<ITEMIDLIST> Parent, Child;
    hr = Pair->GetParentAndItem(&Parent, &Folder, &Child);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    ok(ILIsParent(Parent, Pidl, TRUE), "Incorrect parent\n");
    ok(ILIsEqual(ILFindLastID(Pidl), Child), "Incorrect child\n");

    CComPtr<IShellItem> ParentItem;
    hr = Item->GetParent(&ParentItem);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    for (UINT i = 0; i < 3; ++i)
    {
        CComPtr<IShellItem2> Created;
        if (i == 0)
            hr = WithParent(Parent, NULL, Child, IID_PPV_ARG(IShellItem2, &Created));
        else if (i == 1)
            hr = WithParent(NULL, Folder, Child, IID_PPV_ARG(IShellItem2, &Created));
        else
            hr = Relative(ParentItem, PathFindFileNameW(Path), NULL, IID_PPV_ARG(IShellItem2, &Created));
        ok_hr(hr, S_OK);
        if (FAILED(hr))
            continue;

        CComHeapPtr<WCHAR> Name;
        hr = Created->GetDisplayName(SIGDN_FILESYSPATH, &Name);
        ok_hr(hr, S_OK);
        if (SUCCEEDED(hr))
            ok(!lstrcmpiW(Name, Path), "Case %u returned %ls\n", i, static_cast<PCWSTR>(Name));
        ULONGLONG Size = 0;
        ok_hr(Created->GetUInt64(PKEY_Size, &Size), S_OK);
        ok(Size != 0, "Missing file size in case %u\n", i);
    }
}

START_TEST(ShellItemPropertyStore)
{
    CCoInit ComInit;
    WCHAR Path[MAX_PATH];
    GetSystemDirectoryW(Path, _countof(Path));
    PathAppendW(Path, L"kernel32.dll");
    WIN32_FILE_ATTRIBUTE_DATA Data;
    if (!GetFileAttributesExW(Path, GetFileExInfoStandard, &Data))
    {
        skip("Cannot read kernel32 attributes\n");
        return;
    }

    CComPtr<IShellItem2> Item;
    Item.Attach(CreateItem2(Path));
    if (!Item)
    {
        skip("IShellItem2 unavailable\n");
        return;
    }
    TestStore(Item, &Data);

    CComPtr<IPersistIDList> Persist;
    HRESULT hr = Item->QueryInterface(IID_PPV_ARG(IPersistIDList, &Persist));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    CComHeapPtr<ITEMIDLIST> Pidl;
    hr = Persist->GetIDList(&Pidl);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    HMODULE Shell = GetModuleHandleW(L"shell32.dll");
    TestItemParent(Item, Pidl, Path);
    auto FromPath = (decltype(&SHGetPropertyStoreFromParsingName))GetProcAddress(Shell, "SHGetPropertyStoreFromParsingName");
    auto FromPidl = (decltype(&SHGetPropertyStoreFromIDList))GetProcAddress(Shell, "SHGetPropertyStoreFromIDList");
    if (!FromPath || !FromPidl)
    {
        skip("Property store exports unavailable\n");
        return;
    }
    CComPtr<IPropertyStore> Store;
    ok_hr(FromPath(Path, NULL, GPS_DEFAULT, IID_PPV_ARG(IPropertyStore, &Store)), S_OK);
    Store.Release();
    ok_hr(FromPidl(Pidl, GPS_DEFAULT, IID_PPV_ARG(IPropertyStore, &Store)), S_OK);
}

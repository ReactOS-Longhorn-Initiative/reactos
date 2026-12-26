/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Shell item and selection property lists
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "shelltest.h"
#include <shellutils.h>
#include <strsafe.h>
#include <initguid.h>
#include <propkey.h>

static const WCHAR FirstList[] =
    L"prop:~(31)System.Size;System.Title;*System.Size;System.NotAProperty;System.DateModified";
static const WCHAR SecondList[] = L"prop:(42)System.DateModified;System.Size";

class CTestFile
{
    WCHAR m_Path[MAX_PATH] = {};
    WCHAR m_Class[80] = {};
    bool m_Created = false;
    bool m_Registered = false;

public:
    CComHeapPtr<ITEMIDLIST> Pidl;
    CComPtr<IShellItem2> Item;

    ~CTestFile()
    {
        Item.Release();
        if (m_Created)
            DeleteFileW(m_Path);
        if (m_Registered)
            RegDeleteKeyW(HKEY_CURRENT_USER, m_Class);
    }

    HRESULT Create(
        _In_ UINT Index,
        _In_opt_ PCWSTR List,
        _In_opt_ PCWSTR Suffix = L"")
    {
        WCHAR Directory[MAX_PATH], Extension[40];
        DWORD Length = GetTempPathW(_countof(Directory), Directory);
        if (!Length || Length >= _countof(Directory))
            return E_FAIL;

        StringCchPrintfW(Extension, _countof(Extension), L".roslist%lx%lx%u",
                         GetCurrentProcessId(), GetTickCount(), Index);
        if (List)
        {
            StringCchPrintfW(m_Class, _countof(m_Class), L"Software\\Classes\\%s", Extension);
            DWORD Disposition;
            HKEY Key;
            LSTATUS Error = RegCreateKeyExW(HKEY_CURRENT_USER, m_Class, 0, NULL, REG_OPTION_VOLATILE,
                                            KEY_SET_VALUE, NULL, &Key, &Disposition);
            if (Error)
                return HRESULT_FROM_WIN32(Error);
            m_Registered = Disposition == REG_CREATED_NEW_KEY;
            if (m_Registered)
                Error = RegSetString(Key, NULL, L"PreviewDetails", List);
            RegCloseKey(Key);
            if (!m_Registered || Error)
                return E_FAIL;
        }

        HRESULT hr = StringCchPrintfW(m_Path, _countof(m_Path), L"%sitem%s%s", Directory, Extension, Suffix);
        if (FAILED(hr))
            return hr;
        HANDLE File = CreateFileW(m_Path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (File == INVALID_HANDLE_VALUE)
            return HRESULT_FROM_WIN32(GetLastError());
        CloseHandle(File);
        m_Created = true;

        hr = SHParseDisplayName(m_Path, NULL, &Pidl, 0, NULL);
        if (FAILED(hr))
            return hr;
        CComPtr<IShellItem> Base;
        hr = SHCreateShellItem(NULL, NULL, Pidl, &Base);
        return SUCCEEDED(hr) ? Base->QueryInterface(IID_PPV_ARG(IShellItem2, &Item)) : hr;
    }
};

static
void
CheckEntry(
    _In_ IPropertyDescriptionList *List,
    _In_ UINT Index,
    _In_ REFPROPERTYKEY Expected,
    _In_ DWORD Flags = 0,
    _In_ UINT Width = 0)
{
    CComPtr<IPropertyDescription> Description;
    HRESULT hr = List->GetAt(Index, IID_PPV_ARG(IPropertyDescription, &Description));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    PROPERTYKEY Key = {};
    ok_hr(Description->GetPropertyKey(&Key), S_OK);
    ok(Key == Expected, "Wrong property at index %u\n", Index);

    PROPDESC_VIEW_FLAGS View = PDVF_DEFAULT;
    ok_hr(Description->GetViewFlags(&View), S_OK);
    ok_hex(View & (PDVF_HIDELABEL | PDVF_SHOWONLYIFPRESENT), Flags);
    if (Width)
    {
        UINT Actual = 0;
        ok_hr(Description->GetDefaultColumnWidth(&Actual), S_OK);
        ok_int(Actual, Width);
    }
}

static
void
CheckCount(
    _In_ IPropertyDescriptionList *List,
    _In_ UINT Expected)
{
    UINT Count = 0;
    ok_hr(List->GetCount(&Count), S_OK);
    ok_int(Count, Expected);
    void *Result = (void *)0xdeadbeef;
    ok_hr(List->GetAt(Count, IID_IPropertyDescription, &Result), TYPE_E_OUTOFBOUNDS);
    ok(!Result, "Unexpected result %p\n", Result);
}

static
void
TestItem(
    _In_ IShellItem2 *Item)
{
    PROPVARIANT Value = {};
    ok_hr(Item->GetProperty(PKEY_PropList_PreviewDetails, &Value), S_OK);
    ok_int(Value.vt, VT_LPWSTR);
    if (Value.vt == VT_LPWSTR)
        ok_wstr(Value.pwszVal, FirstList);
    PropVariantClear(&Value);

    CComPtr<IPropertyStore> Store;
    HRESULT hr = Item->GetPropertyStore(GPS_DEFAULT, IID_PPV_ARG(IPropertyStore, &Store));
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        ok_hr(Store->GetValue(PKEY_PropList_PreviewDetails, &Value), S_OK);
        ok_int(Value.vt, VT_LPWSTR);
        if (Value.vt == VT_LPWSTR)
            ok_wstr(Value.pwszVal, FirstList);
        PropVariantClear(&Value);
    }

    CComPtr<IPropertyDescriptionList> List;
    hr = Item->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails, IID_PPV_ARG(IPropertyDescriptionList, &List));
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        CheckCount(List, 4);
        CheckEntry(List, 0, PKEY_Size, PDVF_HIDELABEL, 31);
        CheckEntry(List, 1, PKEY_Title);
        CheckEntry(List, 2, PKEY_Size, PDVF_SHOWONLYIFPRESENT);
        CheckEntry(List, 3, PKEY_DateModified);
    }

    CComPtr<IUnknown> Unknown;
    ok_hr(Item->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails, IID_PPV_ARG(IUnknown, &Unknown)), S_OK);
    void *Result = (void *)0xdeadbeef;
    ok_hr(Item->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails, IID_IShellItem, &Result), E_NOINTERFACE);
    ok(!Result, "Unexpected result %p\n", Result);
    Result = (void *)0xdeadbeef;
    ok_hr(Item->GetPropertyDescriptionList(PKEY_Null, IID_IPropertyDescriptionList, &Result),
          HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    ok(!Result, "Unexpected result %p\n", Result);
    Result = (void *)0xdeadbeef;
    ok_hr(Item->GetPropertyDescriptionList(PKEY_FileName, IID_IPropertyDescriptionList, &Result), E_FAIL);
    ok(!Result, "Unexpected result %p\n", Result);
}

static
void
TestSelection(
    _In_ IShellItemArray *Items,
    _In_ UINT Count,
    _In_ bool Reverse)
{
    CComPtr<IPropertyDescriptionList> List;
    HRESULT hr = Items->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails,
                                                   IID_PPV_ARG(IPropertyDescriptionList, &List));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    CheckCount(List, Count);
    if (Count && Reverse)
    {
        CheckEntry(List, 0, PKEY_DateModified, 0, 42);
        CheckEntry(List, 1, PKEY_Size);
    }
    else if (Count)
    {
        CheckEntry(List, 0, PKEY_Size, PDVF_HIDELABEL, 31);
        CheckEntry(List, 1, PKEY_Size, PDVF_SHOWONLYIFPRESENT);
        CheckEntry(List, 2, PKEY_DateModified);
    }

    void *Result = (void *)0xdeadbeef;
    ok_hr(Items->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails, IID_IShellItem, &Result), E_NOINTERFACE);
    ok(!Result, "Unexpected result %p\n", Result);
}

static
void
TestDefaults(
    _In_ IShellItem2 *File)
{
    CComPtr<IPropertyDescriptionList> List;
    HRESULT hr = File->GetPropertyDescriptionList(PKEY_PropList_PreviewTitle,
                                                 IID_PPV_ARG(IPropertyDescriptionList, &List));
    ok_hr(hr, S_OK);
    if (List)
    {
        CheckEntry(List, 0, PKEY_ItemNameDisplay);
        CheckEntry(List, 1, PKEY_ItemTypeText);
        List.Release();
    }

    CComPtr<IShellItem> Parent;
    hr = File->GetParent(&Parent);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    CComPtr<IShellItem2> Directory;
    hr = Parent->QueryInterface(IID_PPV_ARG(IShellItem2, &Directory));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = Directory->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails,
                                               IID_PPV_ARG(IPropertyDescriptionList, &List));
    ok_hr(hr, S_OK);
    if (List)
    {
        CheckEntry(List, 0, PKEY_DateModified);
        List.Release();
    }

    CTestFile Image;
    hr = Image.Create(5, NULL, L".png");
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        hr = Image.Item->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails,
                                                    IID_PPV_ARG(IPropertyDescriptionList, &List));
        ok_hr(hr, S_OK);
        if (List)
        {
            CheckEntry(List, 0, PKEY_Photo_DateTaken);
            CheckEntry(List, 1, PKEY_Keywords);
            List.Release();
        }
    }

    WCHAR Root[MAX_PATH];
    GetSystemDirectoryW(Root, _countof(Root));
    PathStripToRootW(Root);
    CComHeapPtr<ITEMIDLIST> Pidl;
    hr = SHParseDisplayName(Root, NULL, &Pidl, 0, NULL);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    CComPtr<IShellItem> Drive;
    hr = SHCreateShellItem(NULL, NULL, Pidl, &Drive);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    CComPtr<IShellItem2> DriveItem;
    hr = Drive->QueryInterface(IID_PPV_ARG(IShellItem2, &DriveItem));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = DriveItem->GetPropertyDescriptionList(PKEY_PropList_InfoTip,
                                               IID_PPV_ARG(IPropertyDescriptionList, &List));
    ok_hr(hr, S_OK);
    if (List)
    {
        CheckEntry(List, 0, PKEY_FreeSpace);
        CheckEntry(List, 1, PKEY_Capacity);
    }
}

static void TestLists()
{
    HMODULE Shell = GetModuleHandleW(L"shell32.dll");
    auto FromIds = (decltype(&SHCreateShellItemArrayFromIDLists))GetProcAddress(Shell, "SHCreateShellItemArrayFromIDLists");
    auto FromData = (decltype(&SHCreateShellItemArrayFromDataObject))GetProcAddress(Shell, "SHCreateShellItemArrayFromDataObject");
    if (!FromIds || !FromData)
    {
        skip("Shell item arrays unavailable\n");
        return;
    }

    CTestFile Files[5];
    PCWSTR Lists[] = { FirstList, SecondList, L"prop:System.Author", L"invalid", NULL };
    for (UINT i = 0; i < _countof(Files); ++i)
    {
        HRESULT hr = Files[i].Create(i, Lists[i]);
        ok_hr(hr, S_OK);
        if (FAILED(hr))
            return;
    }

    TestItem(Files[0].Item);
    TestDefaults(Files[4].Item);

    CComPtr<IPropertyDescriptionList> List;
    HRESULT hr = Files[4].Item->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails,
                                                          IID_PPV_ARG(IPropertyDescriptionList, &List));
    ok_hr(hr, S_OK);
    if (List)
    {
        CheckEntry(List, 0, PKEY_DateModified);
        CheckEntry(List, 1, PKEY_Size);
        CheckEntry(List, 2, PKEY_DateCreated);
        List.Release();
    }

    PCIDLIST_ABSOLUTE Ids[] = { Files[0].Pidl, Files[1].Pidl, Files[2].Pidl };
    CComPtr<IShellItemArray> Items;
    hr = FromIds(1, Ids, &Items);
    ok_hr(hr, S_OK);
    if (Items)
    {
        hr = Items->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails,
                                                IID_PPV_ARG(IPropertyDescriptionList, &List));
        ok_hr(hr, S_OK);
        Items.Release();
        if (List)
        {
            CheckCount(List, 4);
            CheckEntry(List, 0, PKEY_Size, PDVF_HIDELABEL, 31);
            List.Release();
        }
    }

    hr = FromIds(2, Ids, &Items);
    ok_hr(hr, S_OK);
    if (Items)
    {
        TestSelection(Items, 3, false);
        Items.Release();
    }

    hr = FromIds(3, Ids, &Items);
    ok_hr(hr, S_OK);
    if (Items)
    {
        TestSelection(Items, 0, false);
        Items.Release();
    }

    Ids[1] = Files[3].Pidl;
    hr = FromIds(2, Ids, &Items);
    ok_hr(hr, S_OK);
    if (Items)
    {
        hr = Items->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails,
                                                IID_PPV_ARG(IPropertyDescriptionList, &List));
        ok_hr(hr, E_FAIL);
        ok(!List, "Expected no list for invalid input\n");
        Items.Release();
    }

    Ids[2] = Files[1].Pidl;
    hr = FromIds(3, Ids, &Items);
    ok_hr(hr, S_OK);
    if (Items)
    {
        TestSelection(Items, 3, false);
        Items.Release();
    }

    CComPtr<IShellFolder> Folder;
    hr = SHBindToParent(Ids[0], IID_PPV_ARG(IShellFolder, &Folder), NULL);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    PCUITEMID_CHILD Children[] = { ILFindLastID(Files[1].Pidl), ILFindLastID(Files[0].Pidl) };
    CComPtr<IDataObject> Data;
    hr = Folder->GetUIObjectOf(NULL, _countof(Children), Children, IID_IDataObject, NULL, (void **)&Data);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    hr = FromData(Data, IID_PPV_ARG(IShellItemArray, &Items));
    ok_hr(hr, S_OK);
    if (Items)
        TestSelection(Items, 2, true);
}

START_TEST(PropertyDescriptionList)
{
    HRESULT hr = CoInitialize(NULL);
    ok(SUCCEEDED(hr), "CoInitialize failed with %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        TestLists();
        CoUninitialize();
    }
}

/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Property description lists for shell items and selections
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "CShellItemProperties.h"

#include <initguid.h>
#include <propkey.h>

bool
SHELL_IsPropertyListKey(
    _In_ REFPROPERTYKEY Key)
{
    return Key.fmtid == PKEY_PropList_PreviewDetails.fmtid || Key == PKEY_PropList_NonPersonal;
}

HRESULT
SHELL_ReadPropertyList(
    _In_ PCIDLIST_ABSOLUTE Pidl,
    _In_ REFPROPERTYKEY Key,
    _Out_ PROPVARIANT *Value)
{
    static const WCHAR Prefix[] = L"System.PropList.";
    PropVariantInit(Value);
    CComHeapPtr<WCHAR> Name;
    HRESULT hr = PSGetNameFromPropertyKey(Key, &Name);
    if (FAILED(hr))
        return hr == TYPE_E_ELEMENTNOTFOUND ? S_OK : hr;
    if (wcsncmp(Name, Prefix, _countof(Prefix) - 1))
        return S_OK;

    PCUITEMID_CHILD Child = ILFindLastID(Pidl);
    CRegKeyHandleArray Classes;
    if (_ILIsFolder(Child))
    {
        AddClassKeyToArray(L"Directory", Classes, Classes);
        AddClassKeyToArray(L"Folder", Classes, Classes);
        AddClassKeyToArray(L"AllFilesystemObjects", Classes, Classes);
    }
    else if (_ILIsValue(Child) || _ILIsDrive(Child))
        AddFSClassKeysToArray(1, &Child, Classes, Classes);
    else
    {
        const GUID *ClassId = _ILGetGUIDPointer(Child);
        if (ClassId)
            AddClsidKeyToArray(*ClassId, Classes, Classes);
    }

    PCWSTR ValueName = static_cast<PWSTR>(Name) + _countof(Prefix) - 1;
    for (UINT i = 0; i < Classes.cKeys; ++i)
    {
        PWSTR Text;
        hr = SHELL_RegGetStringAlloc(Classes.hKeys[i], NULL, ValueName, Text);
        if (SUCCEEDED(hr))
        {
            Value->vt = VT_LPWSTR;
            Value->pwszVal = Text;
            return S_OK;
        }
        if (hr == E_OUTOFMEMORY)
            return hr;
    }
    return S_OK;
}

HRESULT
SHELL_GetItemPropertyList(
    _In_ IShellItem2 *Item,
    _In_ REFPROPERTYKEY Key,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;

    PROPVARIANT Value = {};
    HRESULT hr = Item->GetProperty(Key, &Value);
    if (SUCCEEDED(hr))
    {
        if (Value.vt == VT_EMPTY || Value.vt == VT_NULL)
            hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        else if (Value.vt == VT_LPWSTR || Value.vt == VT_BSTR)
        {
            PCWSTR Text = Value.vt == VT_LPWSTR ? Value.pwszVal : Value.bstrVal;
            hr = PSGetPropertyDescriptionListFromString(Text, riid, Result);
        }
        else
            hr = E_FAIL;
    }
    PropVariantClear(&Value);
    return SUCCEEDED(hr) ? S_OK : hr;
}

static
HRESULT
GetSelectionList(
    _In_ IShellItemArray *Items,
    _In_ DWORD Index,
    _In_ REFPROPERTYKEY Key,
    _COM_Outptr_ IPropertyDescriptionList **List)
{
    CComPtr<IShellItem> Item;
    HRESULT hr = Items->GetItemAt(Index, &Item);
    if (FAILED(hr))
        return hr;

    CComPtr<IShellItem2> Item2;
    hr = Item->QueryInterface(IID_PPV_ARG(IShellItem2, &Item2));
    if (FAILED(hr))
        return hr;
    return SHELL_GetItemPropertyList(Item2, Key, IID_PPV_ARG(IPropertyDescriptionList, List));
}

class CSelectionPropertyList :
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IPropertyDescriptionList
{
    struct Entry
    {
        PROPERTYKEY Key;
        UINT Index;
        bool Present;
    };

    CComPtr<IPropertyDescriptionList> m_First;
    CComHeapPtr<Entry> m_Entries;
    UINT m_Count = 0;

    HRESULT Intersect(
        _In_ IPropertyDescriptionList *List,
        _In_ bool First);

public:
    BEGIN_COM_MAP(CSelectionPropertyList)
        COM_INTERFACE_ENTRY_IID(IID_IPropertyDescriptionList, IPropertyDescriptionList)
    END_COM_MAP()

    HRESULT Initialize(
        _In_ IShellItemArray *Items,
        _In_ REFPROPERTYKEY Key,
        _In_ DWORD Count);

    STDMETHODIMP GetCount(_Out_ UINT *Count) override;
    STDMETHODIMP GetAt(_In_ UINT Index, _In_ REFIID riid, _COM_Outptr_ void **Result) override;
};

STDMETHODIMP
CSelectionPropertyList::GetCount(
    _Out_ UINT *Count)
{
    if (!Count)
        return E_POINTER;
    *Count = m_Count;
    return S_OK;
}

STDMETHODIMP
CSelectionPropertyList::GetAt(
    _In_ UINT Index,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (Index >= m_Count)
        return TYPE_E_OUTOFBOUNDS;
    return m_First->GetAt(m_Entries[Index].Index, riid, Result);
}

HRESULT
CSelectionPropertyList::Intersect(
    _In_ IPropertyDescriptionList *List,
    _In_ bool First)
{
    UINT Count;
    HRESULT hr = List->GetCount(&Count);
    if (FAILED(hr))
        return hr;
    if (First)
    {
        if (Count > SIZE_MAX / sizeof(Entry) || (Count && !m_Entries.Allocate(Count)))
            return E_OUTOFMEMORY;
        m_First = List;
    }

    for (UINT i = 0; i < Count; ++i)
    {
        CComPtr<IPropertyDescription> Description;
        hr = List->GetAt(i, IID_PPV_ARG(IPropertyDescription, &Description));
        if (FAILED(hr))
            return hr;

        PROPERTYKEY Key;
        hr = Description->GetPropertyKey(&Key);
        if (FAILED(hr))
            return hr;
        if (First)
            m_Entries[i] = { Key, i, false };
        else
        {
            for (UINT j = 0; j < m_Count; ++j)
            {
                if (m_Entries[j].Key == Key)
                    m_Entries[j].Present = true;
            }
        }
    }

    if (First)
        m_Count = Count;
    else
    {
        // Keep the first list's order, duplicates and view overrides.
        UINT Kept = 0;
        for (UINT i = 0; i < m_Count; ++i)
        {
            if (m_Entries[i].Present)
            {
                m_Entries[i].Present = false;
                m_Entries[Kept++] = m_Entries[i];
            }
        }
        m_Count = Kept;
    }
    return S_OK;
}

HRESULT
CSelectionPropertyList::Initialize(
    _In_ IShellItemArray *Items,
    _In_ REFPROPERTYKEY Key,
    _In_ DWORD Count)
{
    for (DWORD i = 0; i < Count; ++i)
    {
        CComPtr<IPropertyDescriptionList> List;
        HRESULT hr = GetSelectionList(Items, i, Key, &List);
        if (FAILED(hr))
        {
            // An unavailable intermediate list leaves the current intersection intact.
            if (i + 1 == Count || (hr != E_FAIL && hr != HRESULT_FROM_WIN32(ERROR_NOT_FOUND)))
                return hr;
            continue;
        }
        if (i && !m_Count)
            continue;
        hr = Intersect(List, i == 0);
        if (FAILED(hr))
            return hr;
    }
    return S_OK;
}

HRESULT
SHELL_GetArrayPropertyList(
    _In_ IShellItemArray *Items,
    _In_ REFPROPERTYKEY Key,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;

    DWORD Count;
    HRESULT hr = Items->GetCount(&Count);
    if (FAILED(hr))
        return hr;
    if (!Count)
        return E_FAIL;
    if (Count == 1)
    {
        CComPtr<IPropertyDescriptionList> List;
        hr = GetSelectionList(Items, 0, Key, &List);
        return SUCCEEDED(hr) ? List->QueryInterface(riid, Result) : hr;
    }
    return ShellObjectCreatorInit<CSelectionPropertyList>(Items, Key, Count, riid, Result);
}

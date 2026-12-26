/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Window property store
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <propvarutil.h>

/* Window properties must be readable from the shell process. Strings use global atoms. */
static const ULONG_PTR WindowNullValue = 0xF0000000;

static void
ReleaseWindowValue(
    _In_opt_ HANDLE Data)
{
    if ((ULONG_PTR)Data >= MAXINTATOM && IS_INTRESOURCE(Data))
        GlobalDeleteAtom((ATOM)(ULONG_PTR)Data);
}

static HRESULT
EncodeWindowValue(
    _In_ REFPROPVARIANT Value,
    _Out_ HANDLE *Data)
{
    if (Value.vt == VT_NULL)
    {
        *Data = (HANDLE)WindowNullValue;
        return S_OK;
    }

    CComVariant Text;
    HRESULT hr = PropVariantToVariant(&Value, &Text);
    if (FAILED(hr))
        return hr;

    hr = Text.ChangeType(VT_BSTR);
    if (FAILED(hr))
        return hr;
    BSTR String = V_BSTR(&Text);
    if (!String || !String[0])
        return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
    if (SysStringLen(String) > 255)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    ATOM Atom = GlobalAddAtomW(String);
    if (!Atom)
        return HRESULT_FROM_WIN32(GetLastError());
    *Data = (HANDLE)(ULONG_PTR)Atom;
    return S_OK;
}

static HRESULT
DecodeWindowValue(
    _In_ REFPROPERTYKEY Key,
    _In_ HANDLE Data,
    _Out_ PROPVARIANT *Value)
{
    if ((ULONG_PTR)Data == WindowNullValue)
    {
        Value->vt = VT_NULL;
        return S_OK;
    }

    WCHAR Text[256];
    if (!IS_INTRESOURCE(Data) || !GlobalGetAtomNameW((ATOM)(ULONG_PTR)Data, Text, _countof(Text)))
        return E_FAIL;

    HRESULT hr = InitPropVariantFromString(Text, Value);
    if (FAILED(hr))
        return hr;

    CComPtr<IPropertyDescription> Description;
    hr = PSGetPropertyDescription(Key, IID_PPV_ARG(IPropertyDescription, &Description));
    if (FAILED(hr))
        return S_FALSE;

    VARTYPE Type;
    if (SUCCEEDED(Description->GetPropertyType(&Type)) && Type == VT_BOOL)
    {
        BOOL Flag;
        hr = PropVariantToBoolean(*Value, &Flag);
        if (SUCCEEDED(hr))
        {
            PropVariantClear(Value);
            return InitPropVariantFromBoolean(Flag, Value);
        }
    }
    else
    {
        hr = Description->CoerceToCanonicalValue(Value);
    }
    if (FAILED(hr))
        PropVariantClear(Value);
    return hr;
}

class CWindowPropertyStore :
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IPropertyStore
{
    HWND m_Window;
    CAtlArray<PROPERTYKEY> m_Keys;

    static int CALLBACK
    CollectKey(
        _In_ HWND Window,
        _In_ PWSTR Name,
        _In_ HANDLE Data,
        _In_ ULONG_PTR Context)
    {
        auto Store = reinterpret_cast<CWindowPropertyStore*>(Context);
        PROPERTYKEY Key;
        if (!IS_INTRESOURCE(Name) && Name[0] == L'{' && SUCCEEDED(PSPropertyKeyFromString(Name, &Key)))
        {
            size_t Index = Store->m_Keys.GetCount();
            if (!Store->m_Keys.SetCount(Index + 1))
                return FALSE;
            Store->m_Keys[Index] = Key;
        }
        return TRUE;
    }

    HRESULT Enumerate()
    {
        if (!IsWindow(m_Window))
            return E_FAIL;
        if (m_Keys.GetCount())
            return S_OK;

        int Result = EnumPropsExW(m_Window, CollectKey, reinterpret_cast<LPARAM>(this));
        if (Result <= 0)
        {
            m_Keys.SetCount(0);
            return Result == 0 ? E_OUTOFMEMORY : E_FAIL;
        }
        return S_OK;
    }

public:
    BEGIN_COM_MAP(CWindowPropertyStore)
        COM_INTERFACE_ENTRY_IID(IID_IPropertyStore, IPropertyStore)
    END_COM_MAP()

    HRESULT Initialize(
        _In_ HWND Window)
    {
        m_Window = Window;
        return S_OK;
    }

    STDMETHODIMP GetCount(
        _Out_ DWORD *Count) override
    {
        if (!Count)
            return E_POINTER;

        HRESULT hr = Enumerate();
        *Count = SUCCEEDED(hr) ? (DWORD)m_Keys.GetCount() : 0;
        return hr;
    }

    STDMETHODIMP GetAt(
        _In_ DWORD Index,
        _Out_ PROPERTYKEY *Key) override
    {
        if (!Key)
            return E_POINTER;

        HRESULT hr = Enumerate();
        if (FAILED(hr))
            return hr;
        if (Index >= m_Keys.GetCount())
            return E_INVALIDARG;
        *Key = m_Keys[Index];
        return S_OK;
    }

    STDMETHODIMP GetValue(
        _In_ REFPROPERTYKEY Key,
        _Out_ PROPVARIANT *Value) override
    {
        if (!Value)
            return E_POINTER;
        PropVariantInit(Value);

        WCHAR Name[PKEYSTR_MAX];
        HRESULT hr = PSStringFromPropertyKey(Key, Name, _countof(Name));
        if (FAILED(hr))
            return hr;
        HANDLE Data = GetPropW(m_Window, Name);
        return Data ? DecodeWindowValue(Key, Data, Value) : S_OK;
    }

    STDMETHODIMP SetValue(
        _In_ REFPROPERTYKEY Key,
        _In_ REFPROPVARIANT Value) override
    {
        WCHAR Name[PKEYSTR_MAX];
        HRESULT hr = PSStringFromPropertyKey(Key, Name, _countof(Name));
        if (FAILED(hr))
            return hr;

        m_Keys.SetCount(0);
        if (Value.vt == VT_EMPTY)
        {
            ATOM Atom = GlobalFindAtomW(Name);
            HANDLE Old = Atom ? RemovePropW(m_Window, MAKEINTATOM(Atom)) : NULL;
            if (Old)
            {
                GlobalDeleteAtom(Atom);
                ReleaseWindowValue(Old);
            }
            return S_OK;
        }
        if (!IsWindow(m_Window))
            return HRESULT_FROM_WIN32(ERROR_INVALID_WINDOW_HANDLE);

        HANDLE Data;
        hr = EncodeWindowValue(Value, &Data);
        if (FAILED(hr))
            return hr;

        ATOM Atom = GlobalAddAtomW(Name);
        if (!Atom)
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            ReleaseWindowValue(Data);
            return hr;
        }

        /* Keep one name reference for the lifetime of the property. */
        HANDLE Old = GetPropW(m_Window, MAKEINTATOM(Atom));
        if (!SetPropW(m_Window, MAKEINTATOM(Atom), Data))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            GlobalDeleteAtom(Atom);
            ReleaseWindowValue(Data);
            return hr;
        }
        if (Old)
        {
            GlobalDeleteAtom(Atom);
            ReleaseWindowValue(Old);
        }
        return S_OK;
    }

    STDMETHODIMP Commit() override
    {
        return S_OK;
    }
};

EXTERN_C
HRESULT
WINAPI
SHGetPropertyStoreForWindow(
    _In_ HWND Window,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result)
{
    if (!Window)
        return E_INVALIDARG;
    if (!Result)
        return E_POINTER;
    return ShellObjectCreatorInit<CWindowPropertyStore>(Window, riid, Result);
}

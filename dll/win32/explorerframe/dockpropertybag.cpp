/*
 * PROJECT:     ReactOS ExplorerFrame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     In-memory property bag with the starting position of a docking bar
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

/* The position in this list is the index for SetValue */
static const PCWSTR PropertyNames[] =
{
    L"Side",
    L"Mode",
    L"Left",
    L"Top",
    L"Right",
    L"Bottom",
    L"Deleteable",
    L"X",
    L"Y",
    L"CX",
    L"CY",
};

class EFDockPropertyBag final : public EFObjectBase<IPropertyBag, IDockPropertySeed>
{
public:
    /* IUnknown */
    STDMETHODIMP
    QueryInterface(
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override;

    /* IPropertyBag */
    STDMETHODIMP
    Read(
        _In_ LPCOLESTR Name,
        _Inout_ VARIANT *Value,
        _In_opt_ IErrorLog *ErrorLog) override;
    STDMETHODIMP
    Write(
        _In_ LPCOLESTR Name,
        _In_ VARIANT *Value) override;

    /* IDockPropertySeed */
    STDMETHODIMP
    SetValue(
        _In_ int Index,
        _In_ DWORD Value) override;

private:
    struct
    {
        BOOL IsSet;
        DWORD Value;
    } m_Properties[ARRAYSIZE(PropertyNames)] = {};
};

STDMETHODIMP
EFDockPropertyBag::QueryInterface(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (IsEqualIID(Iid, IID_IUnknown) || IsEqualIID(Iid, IID_IPropertyBag))
    {
        *Object = static_cast<IPropertyBag *>(this);
    }
    else if (IsEqualIID(Iid, IID_IDockPropertySeed))
    {
        *Object = static_cast<IDockPropertySeed *>(this);
    }
    else
    {
        *Object = NULL;
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

/** Ignores the requested type and does not free the old content of the variant */
STDMETHODIMP
EFDockPropertyBag::Read(
    _In_ LPCOLESTR Name,
    _Inout_ VARIANT *Value,
    _In_opt_ IErrorLog *ErrorLog)
{
    for (UINT i = 0; i < ARRAYSIZE(PropertyNames); i++)
    {
        if (wcscmp(Name, PropertyNames[i]))
            continue;

        if (!m_Properties[i].IsSet)
            break;

        V_VT(Value) = VT_I4;
        V_I4(Value) = m_Properties[i].Value;
        return S_OK;
    }

    return E_FAIL;
}

STDMETHODIMP
EFDockPropertyBag::Write(
    _In_ LPCOLESTR Name,
    _In_ VARIANT *Value)
{
    return E_NOTIMPL;
}

STDMETHODIMP
EFDockPropertyBag::SetValue(
    _In_ int Index,
    _In_ DWORD Value)
{
    if (Index < 0 || Index >= (int)ARRAYSIZE(m_Properties))
        return E_INVALIDARG;

    m_Properties[Index].IsSet = TRUE;
    m_Properties[Index].Value = Value;
    return S_OK;
}

HRESULT
WINAPI
CreateDockPropertyBag(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    return CreateObject<EFDockPropertyBag>(Iid, Object);
}

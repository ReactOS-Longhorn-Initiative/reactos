/*
 * PROJECT:     ReactOS ExplorerFrame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Class table and class factories
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

/** One static factory per class, so its references only count for the module */
class EFClassFactory final : public IClassFactory
{
public:
    EFClassFactory(
        _In_ REFCLSID Clsid,
        _In_ PFN_CREATE_OBJECT Create) :
        m_Clsid(Clsid),
        m_Create(Create)
    {
    }

    BOOL
    Serves(
        _In_ REFCLSID Clsid) const
    {
        return IsEqualCLSID(m_Clsid, Clsid);
    }

    /* IUnknown */
    STDMETHODIMP
    QueryInterface(
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    /* IClassFactory */
    STDMETHODIMP
    CreateInstance(
        _In_opt_ IUnknown *Outer,
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override;
    STDMETHODIMP
    LockServer(
        _In_ BOOL Lock) override;

private:
    const CLSID &m_Clsid;
    PFN_CREATE_OBJECT m_Create;
};

/* New classes only need a line here */
static EFClassFactory Factories[] =
{
    { CLSID_DockPropertyBag, CreateDockPropertyBag },
    { CLSID_FolderWindowHost, CreateFolderWindowHost },
};

STDMETHODIMP
EFClassFactory::QueryInterface(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (!IsEqualIID(Iid, IID_IUnknown) && !IsEqualIID(Iid, IID_IClassFactory))
    {
        *Object = NULL;
        return E_NOINTERFACE;
    }

    *Object = static_cast<IClassFactory *>(this);
    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG)
EFClassFactory::AddRef()
{
    LockModule();
    return 2;
}

STDMETHODIMP_(ULONG)
EFClassFactory::Release()
{
    UnlockModule();
    return 1;
}

STDMETHODIMP
EFClassFactory::CreateInstance(
    _In_opt_ IUnknown *Outer,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    *Object = NULL;

    if (Outer)
        return CLASS_E_NOAGGREGATION;

    return m_Create(Iid, Object);
}

STDMETHODIMP
EFClassFactory::LockServer(
    _In_ BOOL Lock)
{
    if (Lock)
        LockModule();
    else
        UnlockModule();

    return S_OK;
}

STDAPI
DllGetClassObject(
    _In_ REFCLSID Clsid,
    _In_ REFIID Iid,
    _Outptr_ void **Object)
{
    *Object = NULL;

    for (EFClassFactory &Factory : Factories)
    {
        if (Factory.Serves(Clsid) && SUCCEEDED(Factory.QueryInterface(Iid, Object)))
            return S_OK;
    }

    return CLASS_E_CLASSNOTAVAILABLE;
}

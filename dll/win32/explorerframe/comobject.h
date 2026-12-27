/*
 * PROJECT:     ReactOS ExplorerFrame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Reference counting for the module and its objects
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

VOID
WINAPI
LockModule(VOID);

VOID
WINAPI
UnlockModule(VOID);

/**
 * Base of every object. Holds the module while the object lives.
 * The derived class provides QueryInterface.
 */
template<typename... Interfaces>
class EFObjectBase : public Interfaces...
{
public:
    EFObjectBase()
    {
        LockModule();
    }

    EFObjectBase(const EFObjectBase &) = delete;
    EFObjectBase &operator=(const EFObjectBase &) = delete;

    STDMETHODIMP_(ULONG) AddRef() override
    {
        return InterlockedIncrement(&m_References);
    }

    STDMETHODIMP_(ULONG) Release() override
    {
        LONG References = InterlockedDecrement(&m_References);

        if (!References)
            delete this;

        return References;
    }

protected:
    virtual ~EFObjectBase()
    {
        UnlockModule();
    }

private:
    LONG m_References = 1;
};

/** Implements PFN_CREATE_OBJECT for a class without constructor arguments */
template<typename T>
HRESULT
WINAPI
CreateObject(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    *Object = NULL;

    T *NewObject = new (std::nothrow) T();
    if (!NewObject)
        return E_OUTOFMEMORY;

    HRESULT Result = NewObject->QueryInterface(Iid, Object);
    NewObject->Release();
    return Result;
}

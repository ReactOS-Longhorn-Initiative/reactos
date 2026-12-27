/*
 * PROJECT:     ReactOS ExplorerFrame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Opens folder windows in the calling process
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

class EFWindowHost final : public EFObjectBase<IFolderWindowHost>
{
public:
    /* IUnknown */
    STDMETHODIMP
    QueryInterface(
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override;

    /* IFolderWindowHost */
    STDMETHODIMP
    OpenAtPoint(
        _In_ PCIDLIST_ABSOLUTE Folder,
        _In_ DWORD Flags,
        _In_ POINT Position,
        _In_ int ShowCommand) override;
    STDMETHODIMP
    OpenAtRect(
        _In_ PCIDLIST_ABSOLUTE Folder,
        _In_ DWORD Flags,
        _In_ const RECT *Bounds,
        _In_ int ShowCommand) override;
};

STDMETHODIMP
EFWindowHost::QueryInterface(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (!IsEqualIID(Iid, IID_IUnknown) && !IsEqualIID(Iid, IID_IFolderWindowHost) &&
        !IsEqualIID(Iid, IID_IFolderWindowHostEx))
    {
        *Object = NULL;
        return E_NOINTERFACE;
    }

    *Object = static_cast<IFolderWindowHost *>(this);
    AddRef();
    return S_OK;
}

/** @unimplemented */
STDMETHODIMP
EFWindowHost::OpenAtPoint(
    _In_ PCIDLIST_ABSOLUTE Folder,
    _In_ DWORD Flags,
    _In_ POINT Position,
    _In_ int ShowCommand)
{
    return E_NOTIMPL;
}

/** @unimplemented */
STDMETHODIMP
EFWindowHost::OpenAtRect(
    _In_ PCIDLIST_ABSOLUTE Folder,
    _In_ DWORD Flags,
    _In_ const RECT *Bounds,
    _In_ int ShowCommand)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
CreateFolderWindowHost(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    return CreateObject<EFWindowHost>(Iid, Object);
}

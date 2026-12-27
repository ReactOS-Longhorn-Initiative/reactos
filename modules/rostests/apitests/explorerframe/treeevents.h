/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     A client for the namespace tree events
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

/* Counts what the tree reports */
class CTreeEvents : public INameSpaceTreeControlEvents
{
public:
    LONG Refs;
    UINT Added, RootsAdded, Deleted, RootsDeleted;
    UINT Selections, BeforeExpand, AfterExpand;

    CTreeEvents() :
        Refs(1), Added(0), RootsAdded(0), Deleted(0), RootsDeleted(0),
        Selections(0), BeforeExpand(0), AfterExpand(0)
    {
    }

    STDMETHODIMP
    QueryInterface(
        _In_ REFIID riid,
        _Outptr_ void **ppv) override
    {
        *ppv = NULL;
        if (riid != IID_IUnknown && riid != IID_INameSpaceTreeControlEvents)
            return E_NOINTERFACE;

        *ppv = this;
        AddRef();
        return S_OK;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&Refs); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&Refs); }

    STDMETHODIMP
    OnItemClick(
        _In_ IShellItem *psi,
        _In_ NSTCEHITTEST nstceHitTest,
        _In_ NSTCECLICKTYPE nstceClickType) override
    {
        return S_FALSE;
    }

    STDMETHODIMP
    OnPropertyItemCommit(
        _In_ IShellItem *psi) override
    {
        return S_FALSE;
    }

    STDMETHODIMP
    OnItemStateChanging(
        _In_ IShellItem *psi,
        _In_ NSTCITEMSTATE nstcisMask,
        _In_ NSTCITEMSTATE nstcisState) override
    {
        return S_OK;
    }

    STDMETHODIMP
    OnItemStateChanged(
        _In_ IShellItem *psi,
        _In_ NSTCITEMSTATE nstcisMask,
        _In_ NSTCITEMSTATE nstcisState) override
    {
        return S_OK;
    }

    STDMETHODIMP
    OnSelectionChanged(
        _In_ IShellItemArray *psiaSelection) override
    {
        DWORD Count = 0;

        Selections++;
        if (psiaSelection)
            psiaSelection->GetCount(&Count);
        ok_int(Count, 1);
        return S_OK;
    }

    STDMETHODIMP
    OnKeyboardInput(
        _In_ UINT uMsg,
        _In_ WPARAM wParam,
        _In_ LPARAM lParam) override
    {
        return S_FALSE;
    }

    STDMETHODIMP
    OnBeforeExpand(
        _In_ IShellItem *psi) override
    {
        BeforeExpand++;
        return S_OK;
    }

    STDMETHODIMP
    OnAfterExpand(
        _In_ IShellItem *psi) override
    {
        AfterExpand++;
        return S_OK;
    }

    STDMETHODIMP
    OnBeginLabelEdit(
        _In_ IShellItem *psi) override
    {
        return S_OK;
    }

    STDMETHODIMP
    OnEndLabelEdit(
        _In_ IShellItem *psi) override
    {
        return S_OK;
    }

    STDMETHODIMP
    OnGetToolTip(
        _In_ IShellItem *psi,
        _Out_writes_(cchTip) LPWSTR pszTip,
        _In_ int cchTip) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    OnBeforeItemDelete(
        _In_ IShellItem *psi) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    OnItemAdded(
        _In_ IShellItem *psi,
        _In_ BOOL fIsRoot) override
    {
        Added++;
        RootsAdded += !!fIsRoot;
        return S_OK;
    }

    STDMETHODIMP
    OnItemDeleted(
        _In_ IShellItem *psi,
        _In_ BOOL fIsRoot) override
    {
        Deleted++;
        RootsDeleted += !!fIsRoot;
        return S_OK;
    }

    STDMETHODIMP
    OnBeforeContextMenu(
        _In_opt_ IShellItem *psi,
        _In_ REFIID riid,
        _Outptr_ void **ppv) override
    {
        *ppv = NULL;
        return E_NOTIMPL;
    }

    STDMETHODIMP
    OnAfterContextMenu(
        _In_opt_ IShellItem *psi,
        _In_ IContextMenu *pcmIn,
        _In_ REFIID riid,
        _Outptr_ void **ppv) override
    {
        *ppv = NULL;
        return E_NOTIMPL;
    }

    STDMETHODIMP
    OnBeforeStateImageChange(
        _In_ IShellItem *psi) override
    {
        return S_OK;
    }

    STDMETHODIMP
    OnGetDefaultIconIndex(
        _In_ IShellItem *psi,
        _Out_ int *piDefaultIcon,
        _Out_ int *piOpenIcon) override
    {
        return E_NOTIMPL;
    }
};

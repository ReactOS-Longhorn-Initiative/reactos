/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation table item pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API TableItemProvider
    : public PatternProvider<TableItemProvider, ITableItemProvider, 10>
    , public ITableItemProvider
{
public:
    TableItemProvider();
    virtual ~TableItemProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual HRESULT STDMETHODCALLTYPE GetColumnHeaderItems(
        _Outptr_result_maybenull_ SAFEARRAY** HeaderItems);
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE GetRowHeaderItems(
        _Outptr_result_maybenull_ SAFEARRAY** HeaderItems);
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
};

class UILIB_API TableItemProxy : public IProxy
{
public:
    TableItemProxy(_In_ const TableItemProxy& Other);
    TableItemProxy();
    TableItemProxy& operator=(_In_ const TableItemProxy& Other);

    static TableItemProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);
    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation table pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API TableProvider
    : public PatternProvider<TableProvider, ITableProvider, 9>
    , public ITableProvider
{
public:
    TableProvider();
    virtual ~TableProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual HRESULT STDMETHODCALLTYPE GetColumnHeaders(
        _Outptr_result_maybenull_ SAFEARRAY** Headers);
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE GetRowHeaders(_Outptr_result_maybenull_ SAFEARRAY** Headers);
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE get_RowOrColumnMajor(_Out_ RowOrColumnMajor* Order);
};

class UILIB_API TableProxy : public IProxy
{
public:
    TableProxy(_In_ const TableProxy& Other);
    TableProxy();
    TableProxy& operator=(_In_ const TableProxy& Other);

    static TableProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI

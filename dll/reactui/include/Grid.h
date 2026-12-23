/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation grid pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API GridProvider
    : public PatternProvider<GridProvider, IGridProvider, 3>
    , public IGridProvider
{
public:
    GridProvider();
    virtual ~GridProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual HRESULT STDMETHODCALLTYPE GetItem(
        _In_ int Row,
        _In_ int Column,
        _Outptr_result_maybenull_ IRawElementProviderSimple** Item);
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE get_ColumnCount(_Out_ int* ColumnCount);
    virtual HRESULT STDMETHODCALLTYPE get_RowCount(_Out_ int* RowCount);
};

class UILIB_API GridProxy : public IProxy
{
public:
    GridProxy(_In_ const GridProxy& Other);
    GridProxy();
    GridProxy& operator=(_In_ const GridProxy& Other);

    static GridProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);

private:
    HRESULT GetColumnCount(_Out_ int* ColumnCount);
    HRESULT GetItem(_In_ UINT Row, _In_ UINT Column,
                    _Outptr_result_maybenull_ IRawElementProviderSimple** Item);
    HRESULT GetRowCount(_Out_ int* RowCount);
};

} // namespace DirectUI

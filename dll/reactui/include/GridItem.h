/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation grid item pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API GridItemProvider
    : public PatternProvider<GridItemProvider, IGridItemProvider, 2>
    , public IGridItemProvider
{
public:
    GridItemProvider();
    virtual ~GridItemProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE get_Column(_Out_ int* Column);
    virtual HRESULT STDMETHODCALLTYPE get_ColumnSpan(_Out_ int* ColumnSpan);
    virtual HRESULT STDMETHODCALLTYPE get_ContainingGrid(
        _Outptr_result_maybenull_ IRawElementProviderSimple** Grid);
    virtual HRESULT STDMETHODCALLTYPE get_Row(_Out_ int* Row);
    virtual HRESULT STDMETHODCALLTYPE get_RowSpan(_Out_ int* RowSpan);
};

class UILIB_API GridItemProxy : public IProxy
{
public:
    GridItemProxy(_In_ const GridItemProxy& Other);
    GridItemProxy();
    GridItemProxy& operator=(_In_ const GridItemProxy& Other);

    static GridItemProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);
    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);

private:
    HRESULT GetColumn(_Out_ int* Column);
    HRESULT GetContainingGrid(_Outptr_result_maybenull_ IRawElementProviderSimple** Grid);
    HRESULT GetRow(_Out_ int* Row);
};

} // namespace DirectUI

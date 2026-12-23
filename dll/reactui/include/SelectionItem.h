/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation selection item pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API SelectionItemProvider
    : public PatternProvider<SelectionItemProvider, ISelectionItemProvider, 7>
    , public ISelectionItemProvider
{
public:
    SelectionItemProvider();
    virtual ~SelectionItemProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual HRESULT STDMETHODCALLTYPE AddToSelection();
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE RemoveFromSelection();
    virtual HRESULT STDMETHODCALLTYPE Select();
    virtual HRESULT STDMETHODCALLTYPE get_IsSelected(_Out_ int* IsSelected);
    virtual HRESULT STDMETHODCALLTYPE get_SelectionContainer(
        _Outptr_result_maybenull_ IRawElementProviderSimple** Container);
};

class UILIB_API SelectionItemProxy : IProxy
{
protected:
    SelectionItemProxy();

public:
    SelectionItemProxy(_In_ const SelectionItemProxy& Other);
    SelectionItemProxy& operator=(_In_ const SelectionItemProxy& Other);

    static SelectionItemProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI

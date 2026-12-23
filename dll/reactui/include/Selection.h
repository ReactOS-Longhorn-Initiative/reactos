/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation selection pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API SelectionProvider
    : public PatternProvider<SelectionProvider, ISelectionProvider, 8>
    , public ISelectionProvider
{
public:
    SelectionProvider();
    virtual ~SelectionProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE GetSelection(_Outptr_result_maybenull_ SAFEARRAY** Selection);
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE get_CanSelectMultiple(_Out_ int* CanSelectMultiple);
    virtual HRESULT STDMETHODCALLTYPE get_IsSelectionRequired(_Out_ int* IsSelectionRequired);
};

class UILIB_API SelectionProxy : public IProxy
{
protected:
    SelectionProxy();

public:
    SelectionProxy(_In_ const SelectionProxy& Other);
    SelectionProxy& operator=(_In_ const SelectionProxy& Other);

    static SelectionProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI

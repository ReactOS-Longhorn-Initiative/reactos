/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation range value pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API RangeValueProvider
    : public PatternProvider<RangeValueProvider, IRangeValueProvider, 4>
    , public IRangeValueProvider
{
public:
    RangeValueProvider();
    virtual ~RangeValueProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE SetValue(_In_ double NewValue);
    virtual HRESULT STDMETHODCALLTYPE get_IsReadOnly(_Out_ int* IsReadOnly);
    virtual HRESULT STDMETHODCALLTYPE get_LargeChange(_Out_ double* LargeChange);
    virtual HRESULT STDMETHODCALLTYPE get_Maximum(_Out_ double* Maximum);
    virtual HRESULT STDMETHODCALLTYPE get_Minimum(_Out_ double* Minimum);
    virtual HRESULT STDMETHODCALLTYPE get_SmallChange(_Out_ double* SmallChange);
    virtual HRESULT STDMETHODCALLTYPE get_Value(_Out_ double* CurrentValue);
};

class UILIB_API RangeValueProxy : public IProxy
{
public:
    RangeValueProxy(_In_ const RangeValueProxy& Other);
    RangeValueProxy& operator=(_In_ const RangeValueProxy& Other);

    static RangeValueProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    RangeValueProxy();

    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI

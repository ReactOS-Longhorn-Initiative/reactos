/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation scroll item pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ScrollItemProvider
    : public PatternProvider<ScrollItemProvider, IScrollItemProvider, 6>
    , public IScrollItemProvider
{
public:
    ScrollItemProvider();
    virtual ~ScrollItemProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE ScrollIntoView();
};

class UILIB_API ScrollItemProxy : public IProxy
{
public:
    ScrollItemProxy(_In_ const ScrollItemProxy& Other);
    ScrollItemProxy();
    ScrollItemProxy& operator=(_In_ const ScrollItemProxy& Other);

    static ScrollItemProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI

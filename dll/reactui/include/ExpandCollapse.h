/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation expand/collapse pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ExpandCollapseProvider
    : public PatternProvider<ExpandCollapseProvider, IExpandCollapseProvider, 1>
    , public IExpandCollapseProvider
{
public:
    ExpandCollapseProvider();
    virtual ~ExpandCollapseProvider();

    virtual ProviderProxyCall GetProxyCreator();

    /* IUnknown */
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual ULONG STDMETHODCALLTYPE Release();

    /* IExpandCollapseProvider */
    virtual HRESULT STDMETHODCALLTYPE Expand();
    virtual HRESULT STDMETHODCALLTYPE Collapse();
    virtual HRESULT STDMETHODCALLTYPE get_ExpandCollapseState(
        _Out_ enum ExpandCollapseState* State);
};

class UILIB_API ExpandCollapseProxy : public IProxy
{
public:
    ExpandCollapseProxy(_In_ const ExpandCollapseProxy& Other);
    ExpandCollapseProxy();
    ExpandCollapseProxy& operator=(_In_ const ExpandCollapseProxy& Other);

    static ExpandCollapseProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation scroll pattern provider and proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ScrollProvider
    : public PatternProvider<ScrollProvider, IScrollProvider, 5>
    , public IScrollProvider
{
public:
    ScrollProvider();
    virtual ~ScrollProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE Scroll(_In_ ScrollAmount HorizontalAmount,
                                             _In_ ScrollAmount VerticalAmount);
    virtual HRESULT STDMETHODCALLTYPE SetScrollPercent(_In_ double HorizontalPercent,
                                                       _In_ double VerticalPercent);
    virtual HRESULT STDMETHODCALLTYPE get_HorizontalScrollPercent(
        _Out_ double* HorizontalScrollPercent);
    virtual HRESULT STDMETHODCALLTYPE get_HorizontalViewSize(_Out_ double* HorizontalViewSize);
    virtual HRESULT STDMETHODCALLTYPE get_HorizontallyScrollable(_Out_ int* HorizontallyScrollable);
    virtual HRESULT STDMETHODCALLTYPE get_VerticalScrollPercent(
        _Out_ double* VerticalScrollPercent);
    virtual HRESULT STDMETHODCALLTYPE get_VerticalViewSize(_Out_ double* VerticalViewSize);
    virtual HRESULT STDMETHODCALLTYPE get_VerticallyScrollable(_Out_ int* VerticallyScrollable);
};

class UILIB_API ScrollProxy : public IProxy
{
public:
    ScrollProxy(_In_ const ScrollProxy& Other);
    ScrollProxy();
    ScrollProxy& operator=(_In_ const ScrollProxy& Other);

    static ScrollProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);

private:
    BaseScrollBar* GetScrollBar(_In_ bool Vertical);
    HRESULT GetScrollPercent(_In_ bool Vertical, _Out_ double* Percent);
    HRESULT GetScrollable(_In_ bool Vertical, _Out_ int* IsScrollable);
    HRESULT GetViewSize(_In_ bool Vertical, _Out_ double* ViewSize);
    HRESULT GetViewer(_Outptr_ class Viewer** Result);
    HRESULT Scroll(_In_ ScrollAmount HorizontalAmount, _In_ ScrollAmount VerticalAmount);
    HRESULT ScrollLine(_In_ bool Vertical, _In_ bool Forward);
    HRESULT ScrollPage(_In_ bool Vertical, _In_ bool Forward);
    HRESULT ScrollToHorizontalPosition(_In_ int Position, _In_ bool Forward);
    HRESULT ScrollToVerticalPosition(_In_ int Position, _In_ bool Forward);
    HRESULT SetPercent(_In_ BaseScrollBar* Bar, _In_ double Percent);
    HRESULT SetScrollPercent(_In_ double HorizontalPercent, _In_ double VerticalPercent);
};

} // namespace DirectUI

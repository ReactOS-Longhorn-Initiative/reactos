/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation toggle pattern provider and proxy
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ToggleProvider
    : public PatternProvider<ToggleProvider, IToggleProvider, 11>
    , public IToggleProvider
{
public:
    ToggleProvider()
    {
    }

    virtual ~ToggleProvider();
    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
    virtual HRESULT STDMETHODCALLTYPE Toggle();
    virtual HRESULT STDMETHODCALLTYPE get_ToggleState(_Out_ ToggleState* State);
};

class UILIB_API ToggleProxy : IProxy
{
public:
    ToggleProxy(_In_ const ToggleProxy& Other);
    ToggleProxy();
    ToggleProxy& operator=(_In_ const ToggleProxy& Other);
    static ToggleProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);
    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);

private:
    HRESULT GetToggleState(_Out_ ToggleState* State);
};

} // namespace DirectUI

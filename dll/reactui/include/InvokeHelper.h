/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation invoke pattern and cross-thread invoke helpers
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API InvokeHelper : public RefcountBase
{
public:
    struct InvokeArgs
    {
    };

    InvokeHelper();
    InvokeHelper(_In_ const InvokeHelper& Other) = delete;
    InvokeHelper& operator=(_In_ const InvokeHelper& Other) = delete;
    virtual ~InvokeHelper();

    HRESULT DoInvoke(_In_ int MethodId, _In_ ElementProvider* Provider,
                     _In_ ProviderProxyCall CreateProxy, _In_ va_list Args);
    int Init(_In_ DWORD ThreadId);
    void Uninit();

private:
    static int WINAPI _WndProc(_In_ void* Context, _In_ HWND Window, _In_ UINT Message,
                               _In_ WPARAM WParam, _In_ LPARAM LParam, _Out_ LRESULT* Result);
    static const UINT s_uInvokeHelperMsg;

    void OnInvoke(_In_ InvokeArgs* Args);
};

class UILIB_API InvokeManager
{
public:
    InvokeManager& operator=(_In_ const InvokeManager& Other);
    static void WINAPI Close();
    static void WINAPI CloseThread();
    static HRESULT WINAPI GetInvokeHelper(_Outptr_ InvokeHelper** Result);
    static HRESULT WINAPI Init();

private:
    static InvokeHelper* WINAPI FindInvokeHelper(_Out_opt_ UINT* Index);
    static UiaArray<InvokeHelper*>* g_pArrayInvokeHelper;
    static CRITICAL_SECTION g_cs;
};

class UILIB_API InvokeProvider
    : public PatternProvider<InvokeProvider, IInvokeProvider, 0>
    , public IInvokeProvider
{
public:
    InvokeProvider();
    virtual ~InvokeProvider();

    virtual ULONG STDMETHODCALLTYPE AddRef();
    virtual ProviderProxyCall GetProxyCreator();
    virtual HRESULT STDMETHODCALLTYPE Invoke();
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(_In_ REFIID InterfaceId,
                                                     _COM_Outptr_ void** Object);
    virtual ULONG STDMETHODCALLTYPE Release();
};

/* DoMethod and Init likely come from a pure interface, not confirmed yet */
class UILIB_API InvokeProxy
{
public:
    InvokeProxy(_In_ const InvokeProxy& Other);
    InvokeProxy();
    InvokeProxy& operator=(_In_ const InvokeProxy& Other);

    static InvokeProxy* WINAPI Create(_In_ Element* Target);
    static bool WINAPI IsPatternSupported(_In_ Element* Target);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

/* Finds the element's provider or creates one: its own, else an HWNDElement or plain one */
template <class T>
HRESULT
WINAPI
ElementProviderManager::GetProvider(
    _In_ Element* Target,
    _In_opt_ InvokeHelper* Helper,
    _Outptr_result_maybenull_ T** Result)
{
    ElementProvider* Provider;
    bool IsHWNDElement;
    HRESULT hr = S_OK;

    *Result = NULL;
    if (!Target)
        return hr;

    Provider = Find(Target);
    IsHWNDElement = Target->GetClassInfoW()->IsSubclassOf(HWNDElement::GetClassInfoPtr());
    if (!Provider)
    {
        hr = Target->GetElementProviderImpl(Helper, &Provider);
        if (hr == E_NOTIMPL)
        {
            if (IsHWNDElement)
            {
                hr = HWNDElementProvider::Create((HWNDElement*)Target, Helper,
                                                 (HWNDElementProvider**)&Provider);
            }
            else
            {
                hr = ElementProvider::Create(Target, Helper, &Provider);
            }
        }

        if (FAILED(hr))
            return hr;
    }

    *Result = static_cast<T*>(Provider);
    return hr;
}

template <class T>
HRESULT
WINAPI
ElementProviderManager::GetProvider(
    _In_ Element* Target,
    _Outptr_result_maybenull_ T** Result)
{
    InvokeHelper* Helper = NULL;
    HRESULT hr = InvokeManager::GetInvokeHelper(&Helper);

    if (SUCCEEDED(hr))
        hr = GetProvider(Target, Helper, Result);

    return hr;
}

} // namespace DirectUI

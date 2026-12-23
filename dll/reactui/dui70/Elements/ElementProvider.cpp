/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation provider and proxy for Element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

namespace DirectUI
{

/* ElementProxy's default constructor is protected, so Create builds this */
class RosuiElementProxy : public ElementProxy
{
public:
    RosuiElementProxy()
    {
    }
};

ElementProvider::ElementProvider()
    : _pe(NULL),
      _pih(NULL),
      _fDeleteCS(false),
      _peKey(NULL)
{
    ZeroMemory(_patternProviders, sizeof(_patternProviders));
}

ElementProvider::~ElementProvider()
{
    if (_pih)
    {
        _pih->Release();
        _pih = NULL;
    }

    ElementProviderManager::Remove(this);

    if (_fDeleteCS)
        DeleteCriticalSection(&_cs);
}

long
WINAPI
ElementProvider::Create(
    _In_ Element* Target,
    _In_opt_ InvokeHelper* Helper,
    _Outptr_ ElementProvider** Result)
{
    ElementProvider* Provider;
    HRESULT hr;

    *Result = NULL;

    Provider = AccHNew<ElementProvider>();
    if (!Provider)
        return E_OUTOFMEMORY;

    hr = Provider->Init(Target, Helper);
    if (FAILED(hr))
    {
        AccHDelete(Provider);
        return hr;
    }

    *Result = Provider;
    return S_OK;
}

long
ElementProvider::DoInvokeArgs(
    _In_ int MethodId,
    _In_opt_ ProviderProxyCall ProxyCall,
    _In_opt_ char* Arguments)
{
    return S_OK;
}

const Element*
ElementProvider::GetElementKey()
{
    return _peKey;
}

void
ElementProvider::TossPatternProvider(
    _In_ Schema::Pattern Pattern)
{
    EnterCriticalSection(&_cs);
    if ((UINT)Pattern < Schema::PatternCount)
        _patternProviders[Pattern] = NULL;
    LeaveCriticalSection(&_cs);
}

unsigned long
WINAPI
ElementProvider::AddRef()
{
    return RefcountBase::AddRef();
}

unsigned long
WINAPI
ElementProvider::Release()
{
    return RefcountBase::Release();
}

long
WINAPI
ElementProvider::QueryInterface(
    _In_ const GUID& InterfaceId,
    _Outptr_ void** Object)
{
    if (!Object)
        return E_INVALIDARG;

    *Object = NULL;

    if (IsEqualIID(InterfaceId, IID_IUnknown) ||
        IsEqualIID(InterfaceId, IID_IRawElementProviderSimple) ||
        IsEqualIID(InterfaceId, IID_IRawElementProviderSimple2))
    {
        *Object = static_cast<IRawElementProviderSimple2*>(this);
    }
    else if (IsEqualIID(InterfaceId, IID_IRawElementProviderFragment))
    {
        *Object = static_cast<IRawElementProviderFragment*>(this);
    }
    else if (IsEqualIID(InterfaceId, IID_IRawElementProviderAdviseEvents))
    {
        *Object = static_cast<IRawElementProviderAdviseEvents*>(this);
    }
    else
    {
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::get_ProviderOptions(
    _Out_ enum ProviderOptions* RetVal)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::GetPatternProvider(
    _In_ PATTERNID PatternId,
    _Outptr_result_maybenull_ IUnknown** RetVal)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::GetPropertyValue(
    _In_ PROPERTYID PropertyId,
    _Out_ VARIANT* RetVal)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::get_HostRawElementProvider(
    _Outptr_result_maybenull_ IRawElementProviderSimple** RetVal)
{
    return S_OK;
}

/*
 * Focuses the element, adds it to the selection when it is selectable, then asks the
 * host window for its context menu as if it came from the keyboard.
 */
HRESULT
STDMETHODCALLTYPE
ElementProvider::ShowContextMenu()
{
    PATTERNID SelectionPattern;
    IUnknown* PatternObject = NULL;
    ISelectionItemProvider* SelectionItem = NULL;
    Element* Root;
    HWND HostWindow = NULL;
    HRESULT hr;

    hr = SetFocus();
    if (FAILED(hr))
        return hr;

    SelectionPattern = Schema::SelectionItemPattern;
    if (SUCCEEDED(GetPatternProvider(SelectionPattern, &PatternObject)) && PatternObject)
    {
        if (SUCCEEDED(PatternObject->QueryInterface(IID_ISelectionItemProvider,
                                                    (void**)&SelectionItem)))
        {
            SelectionItem->AddToSelection();
            SelectionItem->Release();
        }
        PatternObject->Release();
    }

    if (!_pe)
        return UIA_E_ELEMENTNOTAVAILABLE;

    Root = ((Element*)_pe)->GetRoot();
    if (!Root || !Root->GetClassInfoW() ||
        !Root->GetClassInfoW()->IsSubclassOf(HWNDElement::GetClassInfoPtr()))
    {
        return E_FAIL;
    }

    HostWindow = ((HWNDElement*)Root)->GetHWND();
    PostMessageW(HostWindow, WM_CONTEXTMENU, (WPARAM)HostWindow, -1);
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::Navigate(
    _In_ enum NavigateDirection Direction,
    _Outptr_result_maybenull_ IRawElementProviderFragment** RetVal)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::GetRuntimeId(
    _Outptr_result_maybenull_ SAFEARRAY** RetVal)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::get_BoundingRectangle(
    _Out_ UiaRect* RetVal)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::GetEmbeddedFragmentRoots(
    _Outptr_result_maybenull_ SAFEARRAY** RetVal)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::SetFocus()
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::get_FragmentRoot(
    _Outptr_result_maybenull_ IRawElementProviderFragmentRoot** RetVal)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::AdviseEventAdded(
    _In_ EVENTID EventId,
    _In_opt_ SAFEARRAY* PropertyIds)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ElementProvider::AdviseEventRemoved(
    _In_ EVENTID EventId,
    _In_opt_ SAFEARRAY* PropertyIds)
{
    return S_OK;
}

ProviderProxyCall
ElementProvider::GetProxyCreator()
{
    return NULL;
}

volatile const Element*
ElementProvider::GetElement()
{
    return _pe;
}

/* The element is going away; calls from UI Automation fail from now on */
void
ElementProvider::TossElement()
{
    _pe = NULL;
}

/* Registers the provider so ElementProviderManager::Find hands it out for its element */
long
ElementProvider::Init(
    _In_ Element* Target,
    _In_opt_ InvokeHelper* Helper)
{
    HRESULT hr;

    _pe = Target;
    _peKey = Target;

    hr = ElementProviderManager::Init();
    if (FAILED(hr))
        return hr;

    if (!InitializeCriticalSectionAndSpinCount(&_cs, 0))
        return HRESULT_FROM_WIN32(GetLastError());

    _fDeleteCS = true;

    hr = ElementProviderManager::Add(this);
    if (FAILED(hr))
        return hr;

    _pih = Helper;
    if (_pih)
        _pih->AddRef();

    return S_OK;
}

long
ElementProvider::DoInvoke(
    _In_ int MethodId,
    ...)
{
    return S_OK;
}

ElementProxy::ElementProxy(
    _In_ ElementProxy const& Other)
    : ProviderProxy(Other)
{
}

ElementProxy::ElementProxy()
{
}

ElementProxy&
ElementProxy::operator=(
    _In_ ElementProxy const& Other)
{
    ProviderProxy::operator=(Other);
    return *this;
}

ElementProxy*
WINAPI
ElementProxy::Create(
    _In_ Element* Target)
{
    ElementProxy* Proxy = AccHNew<RosuiElementProxy>();

    if (Proxy)
        Proxy->Init(Target);

    return Proxy;
}

/* TODO: dispatch the provider calls once ElementProvider::DoInvoke marshals them here */
long
ElementProxy::DoMethod(
    _In_ int MethodId,
    _In_opt_ char* Arguments)
{
    return E_NOTIMPL;
}

void
ElementProxy::Init(
    _In_ Element* Target)
{
    ProviderProxy::Init(Target);
}

/* TODO: map PropertyIndex to the element's UI Automation properties; reports no value now */
long
ElementProxy::GetProperty(
    _Out_ VARIANT* Result,
    _In_ int PropertyIndex)
{
    VariantInit(Result);
    return S_OK;
}

/* TODO: add the proxy override and native IAccessible flags Windows sets for HWND hosts */
long
ElementProxy::GetProviderOptions(
    _Out_ ProviderOptions* Result)
{
    *Result = (ProviderOptions)(ProviderOptions_ServerSideProvider |
                                ProviderOptions_UseComThreading);
    return S_OK;
}

/* TODO: ask the pattern's support callback; reports every pattern unsupported now */
long
ElementProxy::IsPatternSupported(
    _In_ Schema::Pattern Pattern,
    _Out_ bool* IsSupported)
{
    *IsSupported = false;
    return S_OK;
}

} // namespace DirectUI

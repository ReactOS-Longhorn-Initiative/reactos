/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Provider that supplies the content of an XElement
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

/* Callback used when the creator gives none: no content, no parser */
class RosuiEmptyProviderCallback : public IXProviderCP
{
public:
    long
    CreateDUICP(
        _In_ HWNDElement* Host,
        _In_opt_ HWND ParentWindow,
        _In_opt_ HWND NotifyWindow,
        _Outptr_ Element** Result,
        _Outptr_opt_ DUIXmlParser** Parser) override
    {
        *Parser = NULL;
        return S_OK;
    }

    long
    CreateParserCP(
        _Outptr_ DUIXmlParser** Parser) override
    {
        return E_NOTIMPL;
    }

    void
    DestroyCP() override
    {
    }
};

static RosuiEmptyProviderCallback s_EmptyProviderCallback;

XProvider::XProvider(
    _In_ XProvider const& Other)
{
}

XProvider::XProvider() :
    m_RootElement(NULL),
    m_RefCount(1),
    m_RandomElement(NULL),
    m_ProviderCallback(NULL)
{
}

XProvider::~XProvider()
{
}

XProvider&
XProvider::operator=(
    _In_ XProvider const& Other)
{
    return *this;
}

long
WINAPI
XProvider::Create(
    _In_ Element* Root,
    _In_opt_ IXProviderCP* ProviderCallback,
    _Outptr_ XProvider** Result)
{
    XProvider* Provider = HNewAndZero<XProvider>();
    long hr = E_OUTOFMEMORY;

    if (Provider)
    {
        hr = Provider->Initialize(Root, ProviderCallback);
        if (FAILED(hr))
        {
            HDelete(Provider);
            Provider = NULL;
        }
    }

    *Result = Provider;
    return hr;
}

long
XProvider::CreateParser(
    _Outptr_ DUIXmlParser** Parser)
{
    return S_OK;
}

long
XProvider::Initialize(
    _In_ Element* Root,
    _In_opt_ IXProviderCP* ProviderCallback)
{
    m_RandomElement = Root;
    m_ProviderCallback = ProviderCallback ? ProviderCallback : &s_EmptyProviderCallback;
    return S_OK;
}

unsigned long
WINAPI
XProvider::AddRef()
{
    return 0;
}

long
WINAPI
XProvider::CanSetFocus(
    _Out_ bool* CanFocus)
{
    return S_OK;
}

int
WINAPI
XProvider::ClickDefaultButton()
{
    return 0;
}

long
WINAPI
XProvider::CreateDUI(
    _In_ IXElementCP* ElementCallback,
    _Out_ HWND* Window)
{
    return S_OK;
}

long
WINAPI
XProvider::CreateXBaby(
    _In_ IXElementCP* ElementCallback,
    _In_ HWND ParentWindow,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ IXBaby** Result)
{
    return S_OK;
}

int
WINAPI
XProvider::FindElementWithShortcutAndDoDefaultAction(
    _In_ unsigned short Key,
    _In_ int Flags)
{
    return 0;
}

long
WINAPI
XProvider::ForceThemeChange(
    _In_ UINT_PTR wParam,
    _In_ LONG_PTR lParam)
{
    return S_OK;
}

long
WINAPI
XProvider::GetDesiredSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _Out_ SIZE* Size)
{
    return S_OK;
}

long
WINAPI
XProvider::GetHostedElementID(
    _Out_ unsigned short* Id)
{
    return S_OK;
}

long
WINAPI
XProvider::IsDescendent(
    _In_ Element* Target,
    _Out_ bool* IsChild)
{
    return S_OK;
}

long
WINAPI
XProvider::Navigate(
    _In_ int Direction,
    _Out_ bool* DidNavigate)
{
    return S_OK;
}

long
WINAPI
XProvider::QueryInterface(
    _In_ GUID const& Riid,
    _Outptr_ void** Object)
{
    return S_OK;
}

unsigned long
WINAPI
XProvider::Release()
{
    return 0;
}

long
WINAPI
XProvider::SetButtonClassAcceptsEnterKey(
    _In_ bool Accepts)
{
    return S_OK;
}

long
WINAPI
XProvider::SetDefaultButtonTracking(
    _In_ bool Tracking)
{
    return S_OK;
}

long
WINAPI
XProvider::SetFocus(
    _In_opt_ Element* Target)
{
    return S_OK;
}

long
WINAPI
XProvider::SetParameter(
    _In_ GUID const& Parameter,
    _In_opt_ void* Data)
{
    return S_OK;
}

long
WINAPI
XProvider::SetRegisteredDefaultButton(
    _In_opt_ Element* Button)
{
    return S_OK;
}

Element*
XProvider::GetRoot()
{
    return NULL;
}

void
XProvider::SetHandleEnterKey(
    _In_ bool Handle)
{
}

} // namespace DirectUI

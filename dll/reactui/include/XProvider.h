/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Provider interface that supplies the content of an XElement
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

MIDL_INTERFACE("1e3d87cb-f434-4838-a004-f14e385e736f") IXProvider : public IUnknown
{
public:
    virtual long __stdcall CreateDUI(_In_ IXElementCP* ElementCallback,
                                     _Out_ HWND* Window) = 0;
    virtual long __stdcall SetParameter(_In_ GUID const& Parameter, _In_opt_ void* Data) = 0;
    virtual long __stdcall GetDesiredSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                          _Out_ SIZE* Size) = 0;
    virtual long __stdcall IsDescendent(_In_ Element* Target, _Out_ bool* IsChild) = 0;
    virtual long __stdcall SetFocus(_In_opt_ Element* Target) = 0;
    virtual long __stdcall Navigate(_In_ int Direction, _Out_ bool* DidNavigate) = 0;
    virtual long __stdcall CanSetFocus(_Out_ bool* CanFocus) = 0;
    virtual int __stdcall FindElementWithShortcutAndDoDefaultAction(_In_ unsigned short Key,
                                                                    _In_ int Flags) = 0;
    virtual long __stdcall GetHostedElementID(_Out_ unsigned short* Id) = 0;
    virtual long __stdcall ForceThemeChange(_In_ UINT_PTR wParam, _In_ LONG_PTR lParam) = 0;
    virtual long __stdcall SetDefaultButtonTracking(_In_ bool Tracking) = 0;
    virtual int __stdcall ClickDefaultButton() = 0;
    virtual long __stdcall SetRegisteredDefaultButton(_In_opt_ Element* Button) = 0;
    virtual long __stdcall SetButtonClassAcceptsEnterKey(_In_ bool Accepts) = 0;
};

interface IXBaby;

class UILIB_API XProvider : public IXProvider
{
public:
    XProvider(_In_ XProvider const& Other);
    XProvider();

    virtual long __stdcall CreateDUI(_In_ IXElementCP* ElementCallback, _Out_ HWND* Window);
    virtual long __stdcall SetParameter(_In_ GUID const& Parameter, _In_opt_ void* Data);
    virtual long __stdcall GetDesiredSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                          _Out_ SIZE* Size);
    virtual long __stdcall IsDescendent(_In_ Element* Target, _Out_ bool* IsChild);
    virtual long __stdcall SetFocus(_In_opt_ Element* Target);
    virtual long __stdcall Navigate(_In_ int Direction, _Out_ bool* DidNavigate);
    virtual long __stdcall CanSetFocus(_Out_ bool* CanFocus);
    virtual int __stdcall FindElementWithShortcutAndDoDefaultAction(_In_ unsigned short Key,
                                                                    _In_ int Flags);
    virtual long __stdcall GetHostedElementID(_Out_ unsigned short* Id);
    virtual long __stdcall ForceThemeChange(_In_ UINT_PTR wParam, _In_ LONG_PTR lParam);
    virtual long __stdcall SetDefaultButtonTracking(_In_ bool Tracking);
    virtual int __stdcall ClickDefaultButton();
    virtual long __stdcall SetRegisteredDefaultButton(_In_opt_ Element* Button);
    virtual long __stdcall QueryInterface(_In_ GUID const& Riid, _Outptr_ void** Object);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();

    XProvider& operator=(_In_ XProvider const& Other);

    static long __stdcall Create(_In_ Element* Root, _In_opt_ IXProviderCP* ProviderCallback,
                                 _Outptr_ XProvider** Result);

    long CreateParser(_Outptr_ DUIXmlParser** Parser);
    long Initialize(_In_ Element* Root, _In_opt_ IXProviderCP* ProviderCallback);

    virtual long __stdcall SetButtonClassAcceptsEnterKey(_In_ bool Accepts);
    virtual long __stdcall CreateXBaby(_In_ DirectUI::IXElementCP* ElementCallback,
                                       _In_ HWND ParentWindow, _In_opt_ Element* Parent,
                                       _Inout_opt_ unsigned long* DeferCookie,
                                       _Outptr_ IXBaby** Result);
    virtual ~XProvider();

protected:
    Element* GetRoot();
    void SetHandleEnterKey(_In_ bool Handle);

    Element* m_RootElement;
    ULONG m_RefCount;
    Element* m_RandomElement;
    IXProviderCP* m_ProviderCallback;
};

} // namespace DirectUI

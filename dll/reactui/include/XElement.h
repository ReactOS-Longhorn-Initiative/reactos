/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Window host element that embeds content from an XProvider
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API XElement
    : public HWNDHost
    , public IXElementCP
{
public:
    XElement(_In_ XElement const& Other);
    XElement();
    virtual ~XElement();
    XElement& operator=(_In_ XElement const& Other);
    static long __stdcall Create(_In_ unsigned int CreateFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static long __stdcall Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static unsigned int const s_uButtonFocusChangeMsg;
    static unsigned int const s_uNavigateOutMsg;
    static unsigned int const s_uUnhandledSyscharMsg;
    static UID __stdcall UnhandledSyschar();
    static IClassInfo* __stdcall GetClassInfoPtr();
    static long __stdcall Register();
    static void __stdcall SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    void FreeProvider();
    HWND GetInnerHWND();
    struct IXProvider* GetProvider();
    long Initialize(_In_ unsigned int CreateFlags, _In_opt_ Element* Parent,
                    _Inout_opt_ unsigned long* DeferCookie);
    bool IsDescendent(_In_ Element* Target);
    long SetProvider(_In_opt_ IUnknown* Provider);

    virtual HWND CreateHWND(_In_ HWND Parent);
    virtual IClassInfo* GetClassInfoW();
    virtual void OnEvent(_In_ Event* EventInfo);
    virtual void OnInput(_In_ InputEvent* Input);
    virtual bool OnMessage(_In_ UINT uMsg, _In_ WPARAM wParam, _In_ LPARAM lParam,
                           _Out_ LRESULT* Result);
    virtual bool OnSinkThemeChanged(_In_ UINT uMsg, _In_ WPARAM wParam, _In_ LPARAM lParam,
                                    _Out_ LRESULT* Result);
    virtual bool OnSysChar(_In_ unsigned short Char);
    virtual void SetKeyFocus();

    /* IXElementCP */
    virtual HWND GetNotificationSinkHWND();

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

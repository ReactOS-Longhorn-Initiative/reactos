/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Dialog root hosted inside an XElement through an XProvider
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API XBaby : public DialogElement
{
public:
    XBaby(_In_ XBaby const& Other);
    XBaby();
    virtual ~XBaby();
    XBaby& operator=(_In_ XBaby const& Other);
    void CacheParser(_In_opt_ DUIXmlParser* Parser);

    static long __stdcall Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static long __stdcall Create(_In_ IXElementCP* ElementCallback, _In_ class XProvider* Provider,
                                 _In_ HWND ParentWindow, _In_opt_ Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* __stdcall GetClassInfoPtr();
    static long __stdcall Register();
    static void __stdcall SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    void ForceThemeChange(_In_ UINT_PTR wParam, _In_ LONG_PTR lParam);
    SIZE GetContentDesiredSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight);
    long GetHostedElementID(_Out_ unsigned short* Id);
    long SetToHost(_In_opt_ Element* Hosted);

    virtual bool CanSetFocus();
    virtual long CreateStyleParser(_Outptr_result_maybenull_ DUIXmlParser** Parser);
    virtual Element* GetAdjacent(_In_opt_ Element* From, _In_ int Direction,
                                 _In_opt_ NavReference const* Reference, _In_ unsigned long Flags);
    virtual IClassInfo* GetClassInfoW();
    virtual bool OnChildLostFocus(_In_ Element* Child);
    virtual bool OnChildReceivedFocus(_In_ Element* Child);
    virtual void OnEvent(_In_ Event* EventInfo);
    virtual void OnNoChildWithShortcutFound(_In_ KeyboardEvent* KeyEvent);
    virtual void OnThemeChanged(_In_ ThemeChangedEvent* ThemeEvent);
    virtual void OnWmThemeChanged(_In_ WPARAM wParam, _In_ LPARAM lParam);
    virtual void SetKeyFocus();

    /* Methods introduced by XBaby */
    virtual Element* GetFocusableElement();

protected:
    long Initialize(_In_ IXElementCP* ElementCallback, _In_ XProvider* Provider,
                    _In_ HWND ParentWindow, _In_opt_ Element* Parent,
                    _Inout_opt_ unsigned long* DeferCookie);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Radio button common control wrapper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCRadioButton : public CCBaseCheckRadioButton
{
public:
    CCRadioButton(_In_ const CCRadioButton& Other);
    CCRadioButton();
    virtual ~CCRadioButton();
    CCRadioButton& operator=(_In_ const CCRadioButton& Other);

    static const PropertyInfo* WINAPI AutoGroupingProp();
    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();

    bool GetAutoGrouping();
    HRESULT SetAutoGrouping(_In_ bool AutoGrouping);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual bool OnNotify(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                          _Out_ LRESULT* Result);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

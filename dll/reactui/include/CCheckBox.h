/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Check box common control wrapper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCCheckBox : public CCBaseCheckRadioButton
{
public:
    CCCheckBox(_In_ const CCCheckBox& Other);
    CCCheckBox(_In_ DWORD ButtonStyle = BS_TOP | BS_AUTOCHECKBOX);
    CCCheckBox& operator=(_In_ const CCCheckBox& Other);
    virtual ~CCCheckBox();

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static IClassInfo* WINAPI GetClassInfoPtr();

    virtual IClassInfo* GetClassInfoW();
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual bool OnNotify(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                          _Out_ LRESULT* Result);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

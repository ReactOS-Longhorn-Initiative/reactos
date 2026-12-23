/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Check box glyph button element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CheckBoxGlyph : public Button
{
public:
    CheckBoxGlyph(_In_ const CheckBoxGlyph& Other);
    CheckBoxGlyph();
    virtual ~CheckBoxGlyph();
    CheckBoxGlyph& operator=(_In_ const CheckBoxGlyph& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT Initialize(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    virtual bool OnLostDialogFocus(_In_opt_ IDialogElement* Dialog);
    virtual bool OnReceivedDialogFocus(_In_opt_ IDialogElement* Dialog);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Glyph button used by Expando
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ExpandoButtonGlyph : public Button
{
public:
    ExpandoButtonGlyph(_In_ const ExpandoButtonGlyph& Other);
    ExpandoButtonGlyph();
    virtual ~ExpandoButtonGlyph();
    ExpandoButtonGlyph& operator=(_In_ const ExpandoButtonGlyph& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT Initialize(_In_ UINT ActiveFlags, _In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    virtual bool OnLostDialogFocus(_In_opt_ IDialogElement* DialogElement);
    virtual bool OnReceivedDialogFocus(_In_opt_ IDialogElement* DialogElement);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

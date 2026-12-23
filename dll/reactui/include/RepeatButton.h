/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Button that repeats its click while held
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API RepeatButton : public Button
{
public:
    RepeatButton(_In_ const RepeatButton& Other);
    RepeatButton();
    virtual ~RepeatButton();
    RepeatButton& operator=(_In_ const RepeatButton& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT Initialize(_In_ UINT ActiveFlags, _In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnInput(_In_ InputEvent* Input);

private:
    static void WINAPI _RepeatButtonActionCallback(_In_ GMA_ACTIONINFO* ActionInfo);
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Toggling accessible button element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* All virtuals here override existing slots, so their order is free */
class UILIB_API AutoButton : public AccessibleButton
{
public:
    AutoButton(_In_ const AutoButton& Other);
    AutoButton();
    AutoButton& operator=(_In_ const AutoButton& Other);
    virtual ~AutoButton();

    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static UID WINAPI Toggle();

    virtual IClassInfo* GetClassInfoW();
    virtual void OnEvent(_In_ Event* EventInfo);

    HRESULT Initialize(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

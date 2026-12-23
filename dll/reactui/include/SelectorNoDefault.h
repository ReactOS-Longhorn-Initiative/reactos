/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Selector that starts with no selection
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API SelectorNoDefault : public Selector
{
public:
    SelectorNoDefault(_In_ const SelectorNoDefault& Other);
    SelectorNoDefault();
    virtual ~SelectorNoDefault();
    SelectorNoDefault& operator=(_In_ const SelectorNoDefault& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnEvent(_In_ Event* EventData);
    virtual void OnKeyFocusMoved(_In_opt_ Element* From, _In_opt_ Element* To);
    virtual HRESULT SetSelection(_In_opt_ Element* Selection);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

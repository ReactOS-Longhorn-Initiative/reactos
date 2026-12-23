/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Modern text box element
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* Only the surface DirectDesktop links against. TODO: rich edit hosting. */
class UILIB_API TouchEdit2 : public Element
{
public:
    TouchEdit2();
    virtual ~TouchEdit2();

    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    HRESULT Initialize(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    static const PropertyInfo* WINAPI PromptTextProp();
    LPCWSTR GetPromptText(_Outptr_opt_ Value** TextValue);
    HRESULT SetPromptText(_In_opt_z_ LPCWSTR Text);

    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();

    static IClassInfo* s_pClassInfo;
    const static PropertyInfo* properties[1];
};

} // namespace DirectUI

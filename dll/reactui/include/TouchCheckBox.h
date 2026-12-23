/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Touch check box element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

enum CheckedStateFlags
{
    CheckedStateFlags_NONE,
    CheckedStateFlags_CHECKED
};

struct UILIB_API TouchCheckBox : public TouchButton
{
    CheckedStateFlags GetCheckedState();
    HRESULT SetCheckedState(_In_ CheckedStateFlags State);

    bool GetToggleOnClick();
    HRESULT SetToggleOnClick(_In_ bool ToggleOnClick);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();

    DEFINE_PROPERTY(CheckedState, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(ToggleOnClick, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);

    static IClassInfo* s_pClassInfo;
    const static PropertyInfo* properties[2];
};

} // namespace DirectUI

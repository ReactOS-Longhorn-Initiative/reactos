/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Clickable button element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Button : public Element
{
public:
    Button(_In_ const Button& Other);
    Button();
    virtual ~Button();
    Button& operator=(_In_ const Button& Other);

    HRESULT Initialize(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);
    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);

    static UID WINAPI Click();
    static UID WINAPI Context();

    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual IClassInfo* GetClassInfoW();
    virtual HRESULT DefaultAction();

    bool GetCaptured();
    static IClassInfo* WINAPI GetClassInfoPtr();
    bool GetPressed();

    /* New virtuals introduced by Button */
    virtual bool OnLostDialogFocus(_In_opt_ IDialogElement* Dialog);
    virtual bool OnReceivedDialogFocus(_In_opt_ IDialogElement* Dialog);

    static HRESULT WINAPI Register();
    DEFINE_PROPERTY(Captured, 0, ValueType::Bool, Value::GetBoolFalse, 2, 0);
    DEFINE_PROPERTY(Pressed, 0, ValueType::Bool, Value::GetBoolFalse, 10, 0);
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT SetCaptured(_In_ bool Captured);
    HRESULT SetPressed(_In_ bool Pressed);

    static IClassInfo* s_pClassInfo;

    const static PropertyInfo* properties[2];
};

} // namespace DirectUI

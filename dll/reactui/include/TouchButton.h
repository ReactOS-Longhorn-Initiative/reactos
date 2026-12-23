/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Touch-friendly button element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

struct UILIB_API TouchButton : public RichText
{
    /* Input device that produced a click */
    enum ClickDevice
    {
        ClickDevice_None = 0,
        ClickDevice_Keyboard = 1,
        ClickDevice_Mouse = 2,
        ClickDevice_Pointer = 3,
    };

    TouchButton();
    virtual ~TouchButton();

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);

    HRESULT Initialize(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);

    static UID WINAPI Click();
    static UID WINAPI MultipleClick();
    static UID WINAPI RightClick();

    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void OnEvent(_In_ Event* EventInfo);
    virtual HRESULT DefaultAction();
    virtual void GetImmersiveFocusRectOffsets(_Out_opt_ RECT* Offsets);
    virtual HRESULT GetForegroundColorRef(_Out_opt_ ULONG* ForegroundColor);
    virtual void OnHosted(_In_ Element* NewRoot);
    virtual void OnUnHosted(_In_ Element* OldRoot);
    virtual IClassInfo* GetClassInfoW();

    virtual void FireClickEvent(_In_ UINT ClickCount, _In_ UINT Modifiers,
                                _In_ ClickDevice Device, _In_opt_ POINT* Point);
    virtual void FireRightClickEvent(_In_ UINT Modifiers, _In_opt_ POINT* Point);

    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();

    bool GetPressed();
    HRESULT SetPressed(_In_ bool Pressed);
    bool GetCaptured();
    HRESULT SetCaptured(_In_ bool Captured);
    bool GetShowKeyFocus();
    HRESULT SetShowKeyFocus(_In_ bool ShowKeyFocus);

    DEFINE_PROPERTY(Pressed, 0, ValueType::Bool, Value::GetBoolFalse, 10, 0);
    DEFINE_PROPERTY(Captured, 0, ValueType::Bool, Value::GetBoolFalse, 2, 0);
    DEFINE_PROPERTY(ShowKeyFocus, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    DEFINE_PROPERTY(HandleEnter, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    DEFINE_PROPERTY(HandleGlobalEnter, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    DEFINE_PROPERTY(TreatRightMouseButtonAsLeft, 0, ValueType::Bool, Value::GetBoolFalse,
                    0x26, 0);

    static IClassInfo* s_pClassInfo;
    const static PropertyInfo* properties[6];
};

} // namespace DirectUI

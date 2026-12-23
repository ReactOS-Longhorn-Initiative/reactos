/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Hosted Win32 edit control element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Edit : public HWNDHost
{
public:
    Edit(_In_ const Edit& Other);
    Edit();
    virtual ~Edit();
    Edit& operator=(_In_ const Edit& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static const PropertyInfo* WINAPI DirtyProp();
    static UID WINAPI Enter();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI MultilineProp();
    static const PropertyInfo* WINAPI MaxLengthProp();
    static const PropertyInfo* WINAPI PasswordCharacterProp();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static const PropertyInfo* WINAPI ThemedBorderProp();
    static const PropertyInfo* WINAPI WantTabsProp();

    bool GetDirty();
    int GetMaxLength();
    bool GetMultiline();
    int GetPasswordCharacter();
    bool GetThemedBorder();
    bool GetWantTabs();
    HRESULT Initialize(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);
    HRESULT SetDirty(_In_ bool Dirty);
    HRESULT SetMaxLength(_In_ int MaxLength);
    HRESULT SetMultiline(_In_ bool Multiline);
    HRESULT SetPasswordCharacter(_In_ int PasswordCharacter);
    HRESULT SetThemedBorder(_In_ bool ThemedBorder);
    HRESULT SetWantTabs(_In_ bool WantTabs);

    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual LPCWSTR GetContentStringAsDisplayed(_Outptr_opt_ Value** ContentValue);
    virtual bool IsContentProtected();
    virtual UINT MessageCallback(_In_ LPGMSG Message);
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual bool OnNotify(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                          _Out_ LRESULT* Result);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);

protected:
    virtual HWND CreateHWND(_In_ HWND Parent);
    virtual HWND CreateHWND(_In_ HWND Parent, _In_ bool IsMultiline);

private:
    static IClassInfo* s_pClassInfo;
    UINT GetTextHeight();
    void PropertyChangedCore(_In_ const PropertyInfo* Property, _In_ int Index,
                             _In_opt_ Value* NewValue, _In_ HWND Control);
};

} // namespace DirectUI

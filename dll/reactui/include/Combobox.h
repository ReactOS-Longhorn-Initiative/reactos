/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Hosted Win32 combo box element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Combobox : public HWNDHost
{
public:
    Combobox(_In_ const Combobox& Other);
    Combobox();
    virtual ~Combobox();
    Combobox& operator=(_In_ const Combobox& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static UID WINAPI SelectionChange();
    static const PropertyInfo* WINAPI SelectionProp();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT SetSelection(_In_ int Selection);
    int AddString(_In_z_ LPCWSTR String);
    int GetSelection();
    HRESULT Initialize(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);

    virtual HWND CreateHWND(_In_ HWND Parent);
    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual int OnAdjustWindowSize(_In_ int Width, _In_ int Height, _In_ UINT Flags);
    virtual void OnHosted(_In_ Element* NewRoot);
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual bool OnNotify(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                          _Out_ LRESULT* Result);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

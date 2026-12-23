/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Push button common control wrapper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCPushButton : public CCBase
{
public:
    CCPushButton(_In_ const CCPushButton& Other);
    CCPushButton(_In_ DWORD ButtonStyle = 0);
    CCPushButton& operator=(_In_ const CCPushButton& Other);

    virtual ~CCPushButton();

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static const PropertyInfo* WINAPI OverrideButtonBackgroundProp();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI HasShieldProp();

    HRESULT SetOverrideButtonBackground(_In_ bool Override);
    bool GetHasShield();
    bool GetOverrideButtonBackground();

    virtual HRESULT DefaultAction();
    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual bool OnLostDialogFocus(_In_opt_ IDialogElement* Dialog);
    virtual bool OnMessage(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                           _Out_ LRESULT* Result);
    virtual bool OnNotify(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                          _Out_ LRESULT* Result);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual bool OnReceivedDialogFocus(_In_opt_ IDialogElement* Dialog);

    virtual bool GetButtonColor(_In_ HDC Dc, _Out_ HBRUSH* Brush);
    virtual void OnSelectedPropertyChanged();
    virtual SIZE EstimateContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                     _In_opt_ Surface* TargetSurface);

protected:
    void SetDefaultState(_In_ DWORD NormalType, _In_ DWORD DefaultType);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

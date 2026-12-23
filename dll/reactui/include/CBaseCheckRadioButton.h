/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared base for the check box and radio button common control wrappers
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCBaseCheckRadioButton : public CCPushButton
{
public:
    CCBaseCheckRadioButton(_In_ const CCBaseCheckRadioButton& Other);
    CCBaseCheckRadioButton(_In_ DWORD ButtonStyle);
    CCBaseCheckRadioButton& operator=(_In_ const CCBaseCheckRadioButton& Other);

    virtual ~CCBaseCheckRadioButton();

    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual bool OnLostDialogFocus(_In_opt_ IDialogElement* Dialog);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual bool OnReceivedDialogFocus(_In_opt_ IDialogElement* Dialog);

protected:
    virtual void PostCreate(_In_ HWND Control);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

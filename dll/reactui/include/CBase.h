/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Base class for hosted Win32 common controls
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 *              Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#pragma once

namespace DirectUI
{

/* Callback that gets first look at WM_NOTIFY messages sent by the hosted control */
typedef BOOL (WINAPI *PFN_CC_NOTIFY_HANDLER)(_In_ UINT Message, _In_ WPARAM WParam,
                                             _In_ LPARAM LParam, _Out_ LRESULT* Result,
                                             _In_opt_ PVOID UserData);

class UILIB_API CCBase : public HWNDHost
{
public:
    CCBase(_In_ const CCBase& Other);
    CCBase(_In_ DWORD Style = 0, _In_opt_ LPCWSTR ClassName = NULL);
    CCBase& operator=(_In_ const CCBase& Other);

    virtual ~CCBase();

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI WinStyleProp();

    int GetWinStyle();
    HRESULT Initialize(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);
    void SetNotifyHandler(_In_opt_ PFN_CC_NOTIFY_HANDLER Handler, _In_opt_ PVOID UserData);
    HRESULT SetWinStyle(_In_ int Style);

    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual HWND CreateHWND(_In_ HWND Parent);
    virtual HRESULT DefaultAction();
    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual bool OnNotify(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                          _Out_ LRESULT* Result);

    virtual bool OnCustomDraw(_In_ NMCUSTOMDRAW* CustomDraw, _Out_ LRESULT* Result);
    virtual bool OnLostDialogFocus(_In_opt_ IDialogElement* Dialog);
    virtual bool OnReceivedDialogFocus(_In_opt_ IDialogElement* Dialog);

protected:
    virtual void PostCreate(_In_ HWND Control);

    /* Window style and class the control is created with; WinStyle adds to the style */
    DWORD m_Style;
    LPCWSTR m_WindowClass;
    PFN_CC_NOTIFY_HANDLER m_NotifyHandler;
    PVOID m_NotifyContext;

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

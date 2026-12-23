/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Root element with dialog keyboard handling and a default button
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API DialogElement
    : public HWNDElement
    , public IElementListener
{
public:
    DialogElement(_In_ DialogElement const& Other);
    DialogElement();
    virtual ~DialogElement();
    DialogElement& operator=(_In_ DialogElement const& Other);

    static const PropertyInfo* __stdcall ButtonClassAcceptsEnterKeyProp();
    static long __stdcall Create(_In_ struct HWND__* ParentWindow, _In_ bool IsDoubleBuffered,
                                 _In_ unsigned int CreateFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static const PropertyInfo* __stdcall DefaultButtonTrackingProp();
    static IClassInfo* __stdcall GetClassInfoPtr();
    static const PropertyInfo* __stdcall HandleEnterKeyProp();
    static long __stdcall Register();
    static const PropertyInfo* __stdcall RegisteredDefaultButtonProp();
    static void __stdcall SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    bool GetButtonClassAcceptsEnterKey();
    bool GetDefaultButtonTracking();
    bool GetHandleEnterKey();
    Element* GetRegisteredDefaultButton();
    long SetButtonClassAcceptsEnterKey(_In_ bool Accepts);
    long SetDefaultButtonTracking(_In_ bool Tracking);
    long SetHandleEnterKey(_In_ bool Handle);
    long SetRegisteredDefaultButton(_In_opt_ Element* Button);

    /* Base class overrides */
    virtual void OnDestroy();
    virtual void OnGetDlgCode(_In_ MSG* Message, _Out_ LRESULT* Result);
    virtual void OnInput(_In_ InputEvent* Input);
    virtual void OnKeyFocusMoved(_In_opt_ Element* From, _In_opt_ Element* To);
    virtual void OnListenedEvent(_In_ Element* Source, _In_ Event* EventInfo);
    virtual void OnListenedInput(_In_ Element* Source, _In_ InputEvent* Input);
    virtual void OnListenedPropertyChanged(_In_ Element* Source, _In_ const PropertyInfo* Property,
                                           _In_ int Index, _In_opt_ Value* OldValue,
                                           _In_opt_ Value* NewValue);
    virtual bool OnListenedPropertyChanging(_In_ Element* Source,
                                            _In_ const PropertyInfo* Property, _In_ int Index,
                                            _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void OnListenerAttach(_In_ Element* Source);
    virtual void OnListenerDetach(_In_ Element* Source);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual IClassInfo* GetClassInfoW();

    /* Methods introduced by DialogElement */
    virtual Element* GetDefaultButton();
    virtual bool ClickDefaultButton();
    virtual void UpdateChildFocus(_In_opt_ Element* From, _In_opt_ Element* To);
    virtual bool OnChildLostFocus(_In_ Element* Child);
    virtual bool OnChildReceivedFocus(_In_ Element* Child);

protected:
    void SetRegisteredDefaultButtonSelectedState(_In_ bool Selected);
    static bool __stdcall IsButtonEnabledAndVisible(_In_ Element* Button);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

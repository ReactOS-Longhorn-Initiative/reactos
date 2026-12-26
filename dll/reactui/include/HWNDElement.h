/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Root element that owns the host child window
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API HWNDElement : public ElementWithHWND
{
public:
    HWNDElement(_In_ const HWNDElement& Other);
    HWNDElement();
    virtual ~HWNDElement();
    HWNDElement& operator=(_In_ const HWNDElement& Other);

    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void OnGroupChanged(_In_ int Groups, _In_ bool IsLowPriority);
    virtual void OnInput(_In_ InputEvent* Input);
    virtual void OnDestroy();
    virtual void OnEvent(_In_ Event* EventInfo);
    virtual void UpdateTooltip(_In_opt_ Element* Target);
    virtual void ActivateTooltip(_In_opt_ Element* Target, _In_ unsigned long Flags);
    virtual void RemoveTooltip(_In_opt_ Element* Target);
    virtual IClassInfo* GetClassInfoW();
    virtual long GetAccessibleImpl(_Outptr_ IAccessible** Accessible);

    /* Methods introduced by HWNDElement */
    virtual HWND GetHWND();
    virtual void OnThemeChanged(_In_ ThemeChangedEvent* ThemeEvent);
    virtual void OnImmersiveColorSchemeChanged();
    virtual void OnNoChildWithShortcutFound(_In_ KeyboardEvent* KeyEvent);
    virtual void OnGetDlgCode(_In_ LPMSG Message, _Out_ LRESULT* Result);
    virtual void OnWmThemeChanged(_In_ WPARAM wParam, _In_ LPARAM lParam);
    virtual void OnWmSettingChanged(_In_ WPARAM wParam, _In_ LPARAM lParam);
    virtual void OnCompositionChanged();
    virtual bool CanSetFocus();
    virtual bool IsMSAAEnabled();

    static UID WINAPI CompositionChange();
    static HRESULT WINAPI Create(_In_ HWND ParentWindow, _In_ bool IsDoubleBuffered,
                                 _In_ unsigned int CreateFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual long CreateStyleParser(_Outptr_result_maybenull_ DUIXmlParser** Parser);
    void DelayActivateTooltip();
    Element* ElementFromPoint(_In_ LPPOINT Point);
    static bool WINAPI FindShortcut(_In_ unsigned short Key, _In_ Element* Start,
                                    _Out_ Element** Found, _Out_ int* IsMultiple,
                                    _Out_ int* DidWrap, _In_ int SearchFlags);
    void FlushWorkingSet();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HWNDElement* WINAPI FromHWND(_In_ HWND Window);
    static HWNDElement* WINAPI GetFocusedHWNDElement();
    static Element* WINAPI GetKeyFocusedElement();
    unsigned short GetUIState();
    bool GetWrapKeyboardNavigate();
    long Initialize(_In_ HWND ParentWindow, _In_ bool IsDoubleBuffered,
                    _In_ unsigned int CreateFlags, _In_opt_ Element* Parent,
                    _Inout_opt_ unsigned long* DeferCookie);
    bool IsFirstElement(_In_ Element* Target);
    bool IsLastElement(_In_ Element* Target);
    static long WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    void SetFocus(_In_ bool Focus);
    void SetParentSizeControl(_In_ bool Enable);
    void SetScreenCenter(_In_ bool Enable);
    long SetWrapKeyboardNavigate(_In_ bool Wrap);
    bool ShowAccel();
    bool ShowFocus();
    void ShowUIState(_In_ bool ShowAccelerators, _In_ bool ShowFocusRects);
    static UID WINAPI ThemeChange();
    static UID WINAPI ImmersiveColorSchemeChange();
    static UID WINAPI WindowDpiChanged();
    void ToggleUIState(_In_ bool ShowAccelerators, _In_ bool ShowFocusRects);

    DEFINE_PROPERTY(WrapKeyboardNavigate, 0, ValueType::Bool, Value::GetBoolTrue, 2, 0);

    static LRESULT WINAPI StaticWndProc(_In_ HWND hWnd, _In_ UINT uMsg, _In_ WPARAM wParam,
                                        _In_ LPARAM lParam);
    virtual LRESULT WndProc(_In_ HWND hWnd, _In_ UINT uMsg, _In_ WPARAM wParam,
                            _In_ LPARAM lParam);
    virtual void GetWindowClassNameAndStyle(_Out_opt_ const wchar_t** ClassName,
                                            _Out_opt_ unsigned int* ClassStyle);

    static IClassInfo* s_pClassInfo;

protected:
    virtual void _OnUIStateChanged(_In_ unsigned short OldState, _In_ unsigned short NewState);
    void _FireWindowDpiChangeEvent();
    void _HandleImmersiveColorSchemeChange();

    static bool WINAPI FindShortcutRecursive(_In_ unsigned short Key, _In_ Element* Start,
                                             _Out_ Element** Found, _Out_ int* IsMultiple,
                                             _Out_ int* DidWrap, _In_ int SearchFlags);

private:
    static const PropertyInfo* properties;
    HWND m_RenderWindow;
    HPALETTE m_Palette;
};

class UILIB_API HWNDElementProvider
    : public ElementProvider
    , public IRawElementProviderFragmentRoot
{
public:
    HWNDElementProvider();
    virtual ~HWNDElementProvider();

    HWNDElementProvider& operator=(_In_ const HWNDElementProvider& Other) = delete;

    static long __stdcall Create(_In_ HWNDElement* Owner, _In_ InvokeHelper* Helper,
                                 _Outptr_ HWNDElementProvider** Provider);

    virtual unsigned long __stdcall AddRef();
    virtual long __stdcall QueryInterface(_In_ const struct _GUID& Riid,
                                          _Outptr_ void** Object);
    virtual unsigned long __stdcall Release();

    virtual ProviderProxyCall GetProxyCreator();

    /* IRawElementProviderFragmentRoot */
    virtual long __stdcall ElementProviderFromPoint(_In_ double X, _In_ double Y,
                                                    _Outptr_result_maybenull_
                                                    IRawElementProviderFragment** Fragment);
    virtual long __stdcall GetFocus(_Outptr_result_maybenull_
                                    IRawElementProviderFragment** Fragment);

protected:
    virtual long Init(_In_ HWNDElement* Owner, _In_ InvokeHelper* Helper);
};

/* Slots: DoMethod, Init(Element*) from ElementProxy, then Init(HWNDElement*) */
class UILIB_API HWNDElementProxy : public ElementProxy
{
public:
    HWNDElementProxy(_In_ const HWNDElementProxy& Other);
    HWNDElementProxy& operator=(_In_ const HWNDElementProxy& Other);

    static HWNDElementProxy* __stdcall Create(_In_ HWNDElement* Owner);
    virtual long DoMethod(_In_ int Method, _In_ char* Arguments);
    virtual void Init(_In_ HWNDElement* Owner);

protected:
    HWNDElementProxy();

    long ElementFromPoint(_In_ double X, _In_ double Y,
                          _Outptr_result_maybenull_ IRawElementProviderFragment** Fragment);
    long GetFocus(_Outptr_result_maybenull_ IRawElementProviderFragment** Fragment);
};

} // namespace DirectUI

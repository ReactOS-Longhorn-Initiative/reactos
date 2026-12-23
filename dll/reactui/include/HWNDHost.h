/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that hosts a child window inside the element tree
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

/* HWNDHost::Initialize HostFlags */
#define ROSUI_HHC_CACHEFONT         0x00000001  /* the host owns a font made from its properties */
#define ROSUI_HHC_NOMOUSEFORWARD    0x00000002
#define ROSUI_HHC_NOKEYBOARDFORWARD 0x00000004
#define ROSUI_HHC_SYNCTEXT          0x00000008  /* the window text follows the Content property */
#define ROSUI_HHC_SYNCPAINT         0x00000010  /* the window is painted with the element */

namespace DirectUI
{

class UILIB_API HWNDHost : public ElementWithHWND
{
public:
    HWNDHost(_In_ const HWNDHost& Other);
    HWNDHost();
    HWNDHost& operator=(_In_ const HWNDHost& Other);

    virtual ~HWNDHost();

    long Initialize(_In_ unsigned int HostFlags, _In_ unsigned int CreateFlags,
                    _In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie);
    void Detach();
    unsigned short GetBackgroundOwnerID();
    HWND GetHWNDParent();
    bool GetOptimizeMove();
    bool GetTransparent();
    long GetClientAccessibleImpl(_Outptr_ IAccessible** Accessible);
    long SetBackgroundOwnerID(_In_opt_z_ const wchar_t* OwnerId);
    long SetOptimizeMove(_In_ bool OptimizeMove);
    long SetTransparent(_In_ bool Transparent);

    static long WINAPI Create(_In_ unsigned int HostFlags, _In_ unsigned int CreateFlags,
                              _In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                              _Outptr_ Element** Result);
    static long WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                              _Outptr_ Element** Result);
    static const PropertyInfo* WINAPI BackgroundOwnerIDProp();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI OptimizeMoveProp();
    static long WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static const PropertyInfo* WINAPI ThemeChangedProp();
    static const PropertyInfo* WINAPI TransparentProp();

    /* Element overrides */
    virtual IClassInfo* GetClassInfoW();
    virtual long GetAccessibleImpl(_Outptr_ IAccessible** Accessible);
    virtual bool GetKeyFocused();
    virtual unsigned int MessageCallback(_In_ LPGMSG Message);
    virtual void OnDestroy();
    virtual void OnEvent(_In_ Event* EventInfo);
    virtual void OnInput(_In_ InputEvent* Input);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void Paint(_In_ HDC Dc, _In_ LPCRECT Bounds, _In_opt_ LPCRECT Invalid,
                       _Out_opt_ LPRECT SkipBorder, _Out_opt_ LPRECT SkipContent);
    virtual void SetKeyFocus();
    virtual void SetWindowDirection(_In_ HWND Window);

    /* Methods introduced by HWNDHost */
    virtual HWND GetHWND();
    virtual bool OnMessage(_In_ UINT uMsg, _In_ WPARAM wParam, _In_ LPARAM lParam,
                           _Out_ LRESULT* Result);
    virtual bool OnNotify(_In_ UINT uMsg, _In_ WPARAM wParam, _In_ LPARAM lParam,
                          _Out_ LRESULT* Result);
    virtual bool OnSysChar(_In_ wchar_t Char);
    virtual bool OnSinkThemeChanged(_In_ UINT uMsg, _In_ WPARAM wParam, _In_ LPARAM lParam,
                                    _Out_ LRESULT* Result);
    virtual bool OnCtrlThemeChanged(_In_ UINT uMsg, _In_ WPARAM wParam, _In_ LPARAM lParam,
                                    _Out_ LRESULT* Result);
    virtual void OnWindowStyleChanged(_In_ WPARAM StyleType, _In_ const STYLESTRUCT* Style);
    virtual int OnAdjustWindowSize(_In_ int Width, _In_ int Height, _In_ unsigned int Flags);

protected:
    static void WINAPI AttachCtrlSubclassProc(_In_ HWND Window);
    static LRESULT WINAPI CtrlSubclassProc(_In_ HWND hWnd, _In_ UINT uMsg, _In_ WPARAM wParam,
                                           _In_ LPARAM lParam);

    void PrintRTLControl(_In_ HDC TargetDc, _In_ HDC ControlDc, _In_ const RECT& Bounds);
    long SetThemeChanged(_In_ int ThemeChanged);
    void SyncBackground();
    void SyncDirection();
    void SyncFont();
    void SyncForeground();
    void SyncParent();
    void SyncRect(_In_ unsigned int Flags, _In_ bool ForceSync);
    void SyncStyle();
    void SyncText();
    void SyncVisible();
    int VerifyParentage();
    HWND CreateAccNameLabel(_In_ HWND Window);
    Element* GetBackgroundOwner();
    HFONT GetFont();
    bool GetStaticColor(_In_ HDC Dc, _Out_ HBRUSH* Brush);
    int GetThemeChanged();
    bool IsMoveDeferred();

    /* Element overrides */
    virtual void OnHosted(_In_ Element* NewRoot);
    virtual void OnUnHosted(_In_ Element* OldRoot);

    virtual HWND CreateHWND(_In_ HWND Parent);
    virtual bool EraseBkgnd(_In_ HDC Dc, _Out_ LRESULT* Result);

private:
    static unsigned int const (* __ptr32 g_rgMouseMap)[3];
    static IClassInfo* s_pClassInfo;
    static BOOL __stdcall _CtrlWndProc(_In_ void* This, _In_ HWND hWnd, _In_ UINT uMsg,
                                       _In_ WPARAM wParam, _In_ LPARAM lParam,
                                       _Out_ LRESULT* Result);
    static BOOL WINAPI _SinkWndProc(_In_ void* This, _In_ HWND hWnd, _In_ UINT uMsg,
                                    _In_ WPARAM wParam, _In_ LPARAM lParam,
                                    _Out_ LRESULT* Result);

    void ApplySinkRegion(_In_ RECT const* Bounds, _In_ bool Force);
    long GetAccessibleImpl(_Outptr_ IAccessible** Accessible, _In_ bool IsWindow);
    void GetSinkRect(_In_ RECT const* Bounds, _Out_ LPRECT SinkRect);
    bool HaveWin32Focus();
    void SyncColorsAndFonts();
    void UnvirtualizePosition();
    void _DeleteCtrlWnd();

    bool m_IsCreatePending;
    bool m_IsOptimizeMove;
    bool m_IsMoveDeferred;
    HWND m_CtrlWindow;
    HWND m_SinkWindow;
    WNDPROC m_CtrlOrgProc;
    HWND m_AccNameWindow;
    BOOL m_IsCtrlAttached;
    RECT m_Bounds;
    HFONT m_Font;
    COLORREF m_BackColor;
    HBRUSH m_BackBrush;
    COLORREF m_ForeColor;
    bool m_IsForeColorSet;
    UINT m_HostFlags;
    int m_AnimateCount;
    bool m_IsSentMouseWheel;
    bool m_IsHandledMouseWheel;
    DuiAccessible* m_ClientAccessible;
    DuiAccessible* m_WindowAccessible;

    /* Last mouse message the control forwarded, so it comes back to the control unchanged */
    UINT m_ForwardedMouseMsg;
    WPARAM m_ForwardedMouseWParam;
};

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Window root element with touch tooltips and scale tracking
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* Values of TouchHWNDElement::Flags */
enum TouchHWNDElementFlags
{
    TouchHWNDElementFlags_None = 0x0,
    TouchHWNDElementFlags_AllowBackgroundTooltip = 0x1,
    TouchHWNDElementFlags_TreatRightButtonAsLeft = 0x2,
    TouchHWNDElementFlags_ConstrainTooltipToWorkspace = 0x4,
    TouchHWNDElementFlags_NoAutoFocusRectVisibility = 0x8,
    TouchHWNDElementFlags_DisableTooltips = 0x10,
};

/* Touch keyboard visibility; the keyboard rectangle is valid while showing or shown */
enum IHMState
{
    IHMState_Showing = 0,
    IHMState_Shown = 1,
    IHMState_Hiding = 2,
    IHMState_Hidden = 3,
};

class TouchHWNDElement;

/* Payload of TooltipTimerStarting, TextTooltipShowing and RichTooltipShowing */
struct TouchTooltipEvent : Event
{
    TOUCHTOOLTIP_INPUT Input;

    /* True when the text comes from the content because the element has no tooltip */
    bool UsesContentText;
    TouchHWNDElement* Owner;
};

/* Payload of ForwardingWindowMessage; set fHandled and lResult to answer the message */
struct ForwardedWindowMessageEvent : Event
{
    HWND hWnd;
    UINT uMsg;
    WPARAM wParam;
    LPARAM lParam;
    LRESULT lResult;
};

/* Payload of MonitorPowerSettingsChange */
struct MonitorPowerEvent : Event
{
    bool IsDisplayOff;
};

/* Payload of IHMNotify */
struct IHMNotifyEvent : Event
{
    IHMState State;
    RECT KeyboardRect;
};

class UILIB_API TouchHWNDElement : public HWNDElement
{
public:
    TouchHWNDElement();
    virtual ~TouchHWNDElement();

    static HRESULT WINAPI Create(_In_ HWND ParentWindow, _In_ bool IsDoubleBuffered,
                                 _In_ unsigned int CreateFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    long Initialize(_In_ HWND ParentWindow, _In_ bool IsDoubleBuffered,
                    _In_ unsigned int CreateFlags, _In_opt_ Element* Parent,
                    _Inout_opt_ unsigned long* DeferCookie);

    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual void OnKeyFocusMoved(_In_opt_ Element* From, _In_opt_ Element* To);
    virtual void OnDestroy();
    virtual void OnEvent(_In_ Event* EventInfo);
    virtual unsigned int MessageCallback(_In_ GMSG* Message);
    virtual void UpdateTooltip(_In_opt_ Element* Target);
    virtual void ActivateTooltip(_In_opt_ Element* Target, _In_ unsigned long Flags);
    virtual void RemoveTooltip(_In_opt_ Element* Target);
    virtual IClassInfo* GetClassInfoW();
    virtual bool IsMSAAEnabled();
    virtual LRESULT WndProc(_In_ HWND hWnd, _In_ UINT uMsg, _In_ WPARAM wParam,
                            _In_ LPARAM lParam);

    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();

    static UID WINAPI ForwardingWindowMessage();
    static UID WINAPI IHMNotify();
    static UID WINAPI MonitorPowerSettingsChange();
    static UID WINAPI ProcessingKeyboardNavigation();
    static UID WINAPI RichTooltipShowing();
    static UID WINAPI ScaleChanged();
    static UID WINAPI TextTooltipShowing();
    static UID WINAPI TooltipTimerStarting();

    TouchHWNDElementFlags GetFlags();
    HRESULT SetFlags(_In_ TouchHWNDElementFlags Flags, _In_ TouchHWNDElementFlags Mask);
    bool GetLightDismissIHM();
    HRESULT SetLightDismissIHM(_In_ bool LightDismiss);
    int GetTooltipMaximumLineCount();
    HRESULT SetTooltipMaximumLineCount(_In_ int LineCount);
    Value* GetWindowAccessGradientColor();
    HRESULT SetWindowAccessGradientColor(_In_ Value* Color);

    HRESULT DismissIHMAsync();
    HRESULT GetIHMRect(_Out_ RECT* KeyboardRect);
    IHMState GetIHMState();
    HRESULT RegisterForIHMChanges();
    void UnregisterForIHMChanges();

    HRESULT RegisterForMonitorPowerChanges();
    HRESULT UnregisterForMonitorPowerChanges();
    bool IsRegisteredForAnimationStatusChanges();
    void RegisterForAnimationStatusChanges();
    void UnregisterForAnimationStatusChanges();

    HRESULT HideTouchTooltip();
    HRESULT ShowRichTooltip(_In_ TOUCHTOOLTIP_INPUT Input, _In_ TOUCHTOOLTIP_OPTION_FLAGS Options,
                            _In_opt_ Element* Content);
    HRESULT StartRichTooltipTimer(_In_ TOUCHTOOLTIP_INPUT Input);

    bool ShouldUsePerMonitorScaling();
    void UsePerMonitorScaling(_In_opt_ HMONITOR Monitor);

    static const PropertyInfo* WINAPI FlagsProp();
    DEFINE_PROPERTY(LightDismissIHM, 0, ValueType::Bool, Value::GetBoolFalse, 6, 0);
    DEFINE_PROPERTY(TooltipMaximumLineCount, 0, ValueType::Int, Value::GetIntZero, 6, 0);
    DEFINE_PROPERTY(WindowAccessGradientColor, 0, ValueType::Color, Value::GetColorTrans, 6,
                    0x20000);

    static IClassInfo* s_pClassInfo;

protected:
    virtual void _OnUIStateChanged(_In_ unsigned short OldState, _In_ unsigned short NewState);
    void _ClearTooltipState();
    void _DestroyTooltip();

private:
    friend class RosuiTouchTooltipSink;
    friend class RosuiTooltipTargetListener;

    void _HideFocusRect();
    HRESULT _EnsureTooltip();
    void _SetActiveTooltipElement(_In_opt_ Element* Target, _In_ TOUCHTOOLTIP_INPUT Input);
    Element* _TargetElementFromEventInfo(_In_ Element* Source, _In_ const POINT* Point);
    void _OnTooltipTimerFired(_In_ TOUCHTOOLTIP_INPUT Input, _In_ TOUCHTOOLTIP_TYPE Type);
    HRESULT _ShowTooltipForElement(_In_ TOUCHTOOLTIP_INPUT Input, _In_ Element* Target);
    int _UpdateScaleFactor();
    void _UpdateScaleFactorAndMaybeFireScaleChangeEvent();
    void _FireScaleChangeEvent();
    void _UpdateChildrenForAcceleratorDisplayChange(_In_ Element* Start);
    static bool WINAPI _IsElementContentTruncated(_In_opt_ Element* Target);

    static const PropertyInfo* properties[4];
};

} // namespace DirectUI

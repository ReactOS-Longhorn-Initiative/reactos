/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Window root element with touch tooltips and scale tracking
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"
#include "RosuiSideTable.h"

namespace DirectUI
{

/* HWNDElement::Initialize flag Windows passes for touch roots */
static const UINT s_TouchRootCreateFlag = 0x20;

/* Window message carrying scale change notifications; bit 0 of wParam marks a change */
static const UINT s_ScaleChangeMsg = 1027;

/* Tablet pen service property that turns off press and hold feedback */
static const WCHAR s_PenServiceProperty[] = L"MicrosoftTabletPenServiceProperty";
static const HANDLE s_PenServiceNoPressAndHold = (HANDLE)0x10000;

/* Machine wide switch for light dismiss of the touch keyboard */
static const WCHAR s_DirectUIKey[] = L"Software\\Microsoft\\DirectUI";
static const WCHAR s_LightDismissValue[] = L"LightDismissIHM";

/* Session display on and off notifications, {2B84C20E-AD23-4DDF-93DB-05FFBD7EFCA5} */
static const GUID s_SessionDisplayStatus =
    { 0x2b84c20e, 0xad23, 0x4ddf, { 0x93, 0xdb, 0x05, 0xff, 0xbd, 0x7e, 0xfc, 0xa5 } };

typedef PVOID (WINAPI* ROSUI_REGISTER_POWER_NOTIFY)(HANDLE, LPCGUID, DWORD);
typedef BOOL (WINAPI* ROSUI_UNREGISTER_POWER_NOTIFY)(PVOID);

/* Messages the element offers to its tree through ForwardingWindowMessage */
static const UINT s_ForwardedMessages[] =
{
    WM_SYSCOLORCHANGE,
    WM_SETTINGCHANGE,
    WM_SETCURSOR,
    WM_INPUTLANGCHANGEREQUEST,
    WM_INPUTLANGCHANGE,
    WM_DEADCHAR,
    WM_UNICHAR,
    WM_IME_STARTCOMPOSITION,
    WM_IME_ENDCOMPOSITION,
    WM_IME_COMPOSITION,
    WM_IME_NOTIFY,
    WM_IME_COMPOSITIONFULL,
    WM_IME_CHAR,
    WM_IME_REQUEST,
};

/* State the exported class layout has no room for */
struct RosuiTouchHwndState
{
    ITouchTooltip* Tooltip;
    class RosuiTouchTooltipSink* Sink;
    class RosuiTooltipTargetListener* Listener;

    /* Element the tooltip currently belongs to, watched through Listener */
    Element* TooltipTarget;
    TOUCHTOOLTIP_CREATE_FLAGS TooltipCreateFlags;

    /* Last mouse position in this element's coordinates; starts out at -1,-1 */
    POINT LastMousePoint;

    /* A KeyboardNavigate event is being processed; key focus moves show tooltips */
    bool IsKeyboardNavigating;

    HMONITOR ScaleMonitor;
    PVOID PowerNotify;
    LONG PowerNotifyCount;
    LONG AnimationStatusCount;
};

static
RosuiSideTable<TouchHWNDElement, RosuiTouchHwndState>&
RosuiGetTouchHwndStates()
{
    static RosuiSideTable<TouchHWNDElement, RosuiTouchHwndState> s_Table;
    return s_Table;
}

/* Tooltip callbacks; holds a plain pointer that the owner clears before it goes away */
class RosuiTouchTooltipSink final : public ITouchTooltipEventSink
{
public:
    RosuiTouchTooltipSink(
        _In_ TouchHWNDElement* Owner)
        : m_RefCount(1),
          m_Owner(Owner)
    {
    }

    void
    Detach()
    {
        m_Owner = NULL;
    }

    virtual HRESULT STDMETHODCALLTYPE
    QueryInterface(
        _In_ REFIID Riid,
        _Outptr_ void** Object)
    {
        if (!Object)
            return E_POINTER;

        *Object = NULL;
        if (!IsEqualIID(Riid, IID_IUnknown))
            return E_NOINTERFACE;

        *Object = static_cast<ITouchTooltipEventSink*>(this);
        AddRef();
        return S_OK;
    }

    virtual ULONG STDMETHODCALLTYPE
    AddRef()
    {
        return (ULONG)InterlockedIncrement(&m_RefCount);
    }

    virtual ULONG STDMETHODCALLTYPE
    Release()
    {
        LONG Remaining = InterlockedDecrement(&m_RefCount);

        if (!Remaining)
            delete this;
        return (ULONG)Remaining;
    }

    virtual HRESULT STDMETHODCALLTYPE
    OnShowTimer(
        _In_ TOUCHTOOLTIP_INPUT Input,
        _In_ TOUCHTOOLTIP_TYPE Type,
        _In_ BOOL IsReshow)
    {
        if (m_Owner)
            m_Owner->_OnTooltipTimerFired(Input, Type);
        return S_OK;
    }

    virtual HRESULT STDMETHODCALLTYPE
    OnHide()
    {
        if (m_Owner)
            m_Owner->_ClearTooltipState();
        return S_OK;
    }

private:
    LONG m_RefCount;
    TouchHWNDElement* m_Owner;
};

/* Drops the tooltip when the element it belongs to is destroyed */
class RosuiTooltipTargetListener final : public IElementListener
{
public:
    RosuiTooltipTargetListener(
        _In_ TouchHWNDElement* Owner)
        : m_Owner(Owner)
    {
    }

    virtual void
    OnListenerAttach(
        _In_ Element* Source)
    {
    }

    virtual void
    OnListenerDetach(
        _In_ Element* Source)
    {
        RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(m_Owner);

        if (State && State->TooltipTarget == Source)
            m_Owner->_ClearTooltipState();
    }

    virtual bool
    OnListenedPropertyChanging(
        _In_ Element* Source,
        _In_ const PropertyInfo* Property,
        _In_ int Store,
        _In_ Value* OldValue,
        _In_ Value* NewValue)
    {
        return true;
    }

    virtual void
    OnListenedPropertyChanged(
        _In_ Element* Source,
        _In_ const PropertyInfo* Property,
        _In_ int Store,
        _In_ Value* OldValue,
        _In_ Value* NewValue)
    {
    }

    virtual void
    OnListenedInput(
        _In_ Element* Source,
        _Inout_ InputEvent* Input)
    {
    }

    virtual void
    OnListenedEvent(
        _In_ Element* Source,
        _In_ Event* EventToHandle)
    {
    }

private:
    TouchHWNDElement* m_Owner;
};

IClassInfo* TouchHWNDElement::s_pClassInfo;

/* Element type of the unnamed enum map pointer in PropertyInfo */
template <class T> struct TouchMapEntry;
template <class T> struct TouchMapEntry<T*> { typedef T type; };

/* Markup names of the Flags bits */
static TouchMapEntry<decltype(PropertyInfo::EnumValueMap)>::type s_FlagNames[] =
{
    { (const wchar_t*)L"None", TouchHWNDElementFlags_None },
    { (const wchar_t*)L"AllowBackgroundTooltip", TouchHWNDElementFlags_AllowBackgroundTooltip },
    { (const wchar_t*)L"TreatRightButtonAsLeft", TouchHWNDElementFlags_TreatRightButtonAsLeft },
    { (const wchar_t*)L"ConstrainTooltipToWorkspace",
      TouchHWNDElementFlags_ConstrainTooltipToWorkspace },
    { (const wchar_t*)L"NoAutoFocusRectVisibility",
      TouchHWNDElementFlags_NoAutoFocusRectVisibility },
    { (const wchar_t*)L"DisableTooltips", TouchHWNDElementFlags_DisableTooltips },
    { NULL, 0 }
};

const PropertyInfo*
WINAPI
TouchHWNDElement::FlagsProp()
{
    static PropertyInfoData s_Data = {};
    static PropCapability s_Type = { ValueType::Int, 0, UINT_MAX };
    static PropertyInfo s_Info = { (const wchar_t*)L"Flags", 6, 0, &s_Type, s_FlagNames,
                                   Value::GetIntZero, &s_Data };

    return &s_Info;
}

const PropertyInfo* TouchHWNDElement::properties[4] =
{
    TouchHWNDElement::FlagsProp(),
    TouchHWNDElement::LightDismissIHMProp(),
    TouchHWNDElement::TooltipMaximumLineCountProp(),
    TouchHWNDElement::WindowAccessGradientColorProp()
};

static
UID
RosuiTouchEventId(
    _In_ const BYTE* Anchor)
{
    UID EventId;

    EventId.m_Value = (PVOID)Anchor;
    return EventId;
}

/* Effective scale in percent for the system DPI */
static
int
RosuiSystemScalePercent()
{
    HDC ScreenDc = GetDC(NULL);
    int Dpi = 96;

    if (ScreenDc)
    {
        Dpi = GetDeviceCaps(ScreenDc, LOGPIXELSX);
        ReleaseDC(NULL, ScreenDc);
    }

    return MulDiv(Dpi, 100, 96);
}

/* Resolved at run time; user32 builds without the power setting calls lack them */
static
PVOID
RosuiRegisterDisplayPowerNotify(
    _In_ HWND Window)
{
    ROSUI_REGISTER_POWER_NOTIFY Register;

    Register = (ROSUI_REGISTER_POWER_NOTIFY)GetProcAddress(GetModuleHandleW(L"user32.dll"),
                                                           "RegisterPowerSettingNotification");
    if (!Register)
    {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return NULL;
    }

    return Register(Window, &s_SessionDisplayStatus, DEVICE_NOTIFY_WINDOW_HANDLE);
}

static
BOOL
RosuiUnregisterPowerNotify(
    _In_ PVOID Notify)
{
    ROSUI_UNREGISTER_POWER_NOTIFY Unregister;

    Unregister = (ROSUI_UNREGISTER_POWER_NOTIFY)GetProcAddress(GetModuleHandleW(L"user32.dll"),
                                                               "UnregisterPowerSettingNotification");
    if (!Unregister)
    {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return FALSE;
    }

    return Unregister(Notify);
}

TouchHWNDElement::TouchHWNDElement()
{
}

TouchHWNDElement::~TouchHWNDElement()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);

    if (!State)
        return;

    _DestroyTooltip();
    _ClearTooltipState();
    delete State->Listener;
    RosuiGetTouchHwndStates().Forget(this);
}

HRESULT
WINAPI
TouchHWNDElement::Create(
    _In_ HWND ParentWindow,
    _In_ bool IsDoubleBuffered,
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    TouchHWNDElement* NewElement;
    HRESULT hr;

    *Result = NULL;

    NewElement = HNewAndZero<TouchHWNDElement>();
    if (!NewElement)
        return E_OUTOFMEMORY;

    hr = NewElement->Initialize(ParentWindow, IsDoubleBuffered, CreateFlags, Parent, DeferCookie);
    if (FAILED(hr))
    {
        NewElement->Destroy(true);
        return hr;
    }

    *Result = NewElement;
    return S_OK;
}

long
TouchHWNDElement::Initialize(
    _In_ HWND ParentWindow,
    _In_ bool IsDoubleBuffered,
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    static LONG s_LightDismissSetting = -1;
    RosuiTouchHwndState* State;
    HRESULT hr;

    State = RosuiGetTouchHwndStates().Get(this);
    State->LastMousePoint.x = -1;
    State->LastMousePoint.y = -1;
    if (!State->Listener)
        State->Listener = new RosuiTooltipTargetListener(this);

    hr = HWNDElement::Initialize(ParentWindow, IsDoubleBuffered,
                                 CreateFlags | s_TouchRootCreateFlag, Parent, DeferCookie);
    if (FAILED(hr))
        return hr;

    /* The registry switch is read once per process */
    if (s_LightDismissSetting < 0)
    {
        DWORD Data = 0;
        DWORD DataSize = sizeof(Data);
        LONG Enabled = 0;

        if (RegGetValueW(HKEY_LOCAL_MACHINE, s_DirectUIKey, s_LightDismissValue, RRF_RT_REG_DWORD,
                         NULL, &Data, &DataSize) == ERROR_SUCCESS && Data)
        {
            Enabled = 1;
        }
        InterlockedExchange(&s_LightDismissSetting, Enabled);
    }

    if (s_LightDismissSetting == 1)
        SetLightDismissIHM(true);

    /* TODO: register for scale change notifications once shcore offers them */
    _UpdateScaleFactor();
    _HideFocusRect();
    SetPropW(GetHWND(), s_PenServiceProperty, s_PenServiceNoPressAndHold);
    return S_OK;
}

/*
 * Window activation brings back focus rectangles and access keys as the window last had
 * them, deactivation drops the tooltip, and the work area flag recreates the tooltip.
 */
void
TouchHWNDElement::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    bool IsLocalStore = (Property && (Property->Flags & 3) == Index);

    if (IsLocalStore && NewValue && Property == WindowActiveProp())
    {
        if (NewValue->GetBool())
        {
            if (!(GetFlags() & TouchHWNDElementFlags_NoAutoFocusRectVisibility))
            {
                WORD AccelAction = (GetUIState() & UISF_HIDEACCEL) ? UIS_SET : UIS_CLEAR;

                SendMessageW(GetHWND(), WM_CHANGEUISTATE,
                             MAKEWPARAM(UIS_INITIALIZE, UISF_HIDEFOCUS), 0);
                SendMessageW(GetHWND(), WM_CHANGEUISTATE,
                             MAKEWPARAM(AccelAction, UISF_HIDEACCEL), 0);
            }
        }
        else
        {
            _ClearTooltipState();
            _HideFocusRect();
        }
    }
    else if (IsLocalStore && NewValue && OldValue && Property == FlagsProp())
    {
        bool WasConstrained =
            (OldValue->GetInt() & TouchHWNDElementFlags_ConstrainTooltipToWorkspace) != 0;
        bool IsConstrained =
            (NewValue->GetInt() & TouchHWNDElementFlags_ConstrainTooltipToWorkspace) != 0;

        if (WasConstrained != IsConstrained)
        {
            RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Get(this);
            UINT CreateFlags = State->TooltipCreateFlags;

            if (IsConstrained)
                CreateFlags |= TOUCHTOOLTIP_CREATE_CONSTRAIN_WORKAREA;
            else
                CreateFlags &= ~TOUCHTOOLTIP_CREATE_CONSTRAIN_WORKAREA;

            State->TooltipCreateFlags = (TOUCHTOOLTIP_CREATE_FLAGS)CreateFlags;
            _ClearTooltipState();
            _DestroyTooltip();
        }
    }

    /* TODO: LightDismissIHM needs the touch keyboard service, which is not there yet */
    HWNDElement::OnPropertyChanged(Property, Index, OldValue, NewValue);
}

/* Mouse movement over the tree picks the tooltip element; other mouse input dismisses it */
void
TouchHWNDElement::OnInput(
    _Inout_ InputEvent* Input)
{
    if (Input->nStage <= GMF_ROUTED && Input->nDevice == GINPUT_MOUSE)
    {
        MouseEvent* Mouse = (MouseEvent*)Input;

        if (Input->nCode == GMOUSE_MOVE)
        {
            RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Get(this);
            POINT Mapped = {};

            MapElementPoint(Input->peTarget, &Mouse->ptClientPxl, &Mapped);
            if (Mapped.x != State->LastMousePoint.x || Mapped.y != State->LastMousePoint.y)
            {
                State->LastMousePoint = Mapped;
                _SetActiveTooltipElement(
                    _TargetElementFromEventInfo(Input->peTarget, &Mouse->ptClientPxl),
                    TOUCHTOOLTIP_INPUT_MOUSE);
            }
        }
        else if (Input->nCode != GMOUSE_HOVER)
        {
            if (Input->nCode == GMOUSE_DOWN)
                _HideFocusRect();
            _ClearTooltipState();
        }
    }

    /* TODO: pointer input once DUser delivers it */
    HWNDElement::OnInput(Input);
}

/* While keyboard navigation runs, the newly focused element shows its tooltip */
void
TouchHWNDElement::OnKeyFocusMoved(
    _In_opt_ Element* From,
    _In_opt_ Element* To)
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);

    if (State && State->IsKeyboardNavigating)
    {
        Element* Target = NULL;

        if (To && (To->GetTooltip() || _IsElementContentTruncated(To)))
            Target = To;
        _SetActiveTooltipElement(Target, TOUCHTOOLTIP_INPUT_KEYBOARD);
    }

    Element::OnKeyFocusMoved(From, To);
}

void
TouchHWNDElement::OnDestroy()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);

    if (State && State->PowerNotify && RosuiUnregisterPowerNotify(State->PowerNotify))
        State->PowerNotify = NULL;

    HWNDElement::OnDestroy();
}

/*
 * A KeyboardNavigate event posts ProcessingKeyboardNavigation back to this element, so key
 * focus moves made while handling it count as keyboard driven until the posted event lands.
 */
void
TouchHWNDElement::OnEvent(
    _In_ Event* EventInfo)
{
    if (EventInfo->nStage <= GMF_ROUTED)
    {
        if (EventInfo->uidType.m_Value == ProcessingKeyboardNavigation().m_Value)
        {
            EventInfo->fHandled = true;
            RosuiGetTouchHwndStates().Get(this)->IsKeyboardNavigating = false;
        }
        else if (EventInfo->uidType.m_Value == KeyboardNavigate().m_Value)
        {
            Event* Marker = HNewAndZero<Event>();

            if (Marker)
            {
                Marker->uidType = ProcessingKeyboardNavigation();
                PostEvent(Marker);
                RosuiGetTouchHwndStates().Get(this)->IsKeyboardNavigating = true;
            }
        }
        else if (EventInfo->uidType.m_Value == ScaleChanged().m_Value)
        {
            /* TODO: reload style sheets once HWNDElement tracks them */
            if (m_Gadget)
                InvalidateGadget(m_Gadget);
        }
    }

    if (!EventInfo->fHandled)
        HWNDElement::OnEvent(EventInfo);
}

/* With TreatRightButtonAsLeft, right button mouse messages arrive as left button ones */
unsigned int
TouchHWNDElement::MessageCallback(
    _In_ GMSG* Message)
{
    if (Message->Message == DUSER_MOUSE)
    {
        MouseMsg* Mouse = (MouseMsg*)Message;

        if ((Mouse->Flags & GMF_EVENT) <= GMF_ROUTED &&
            Mouse->Device == GINPUT_MOUSE &&
            Mouse->Button == GBUTTON_RIGHT &&
            (GetFlags() & TouchHWNDElementFlags_TreatRightButtonAsLeft))
        {
            Mouse->Button = GBUTTON_LEFT;
        }
    }

    return DUSER_RESULT_UNHANDLED;
}

/* The touch tooltip replaces the classic tooltip control */
void
TouchHWNDElement::UpdateTooltip(
    _In_opt_ Element* Target)
{
}

void
TouchHWNDElement::ActivateTooltip(
    _In_opt_ Element* Target,
    _In_ unsigned long Flags)
{
}

void
TouchHWNDElement::RemoveTooltip(
    _In_opt_ Element* Target)
{
}

IClassInfo*
TouchHWNDElement::GetClassInfoW()
{
    return s_pClassInfo;
}

bool
TouchHWNDElement::IsMSAAEnabled()
{
    return false;
}

LRESULT
TouchHWNDElement::WndProc(
    _In_ HWND hWnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
    UINT Index;

    for (Index = 0; Index < _countof(s_ForwardedMessages); Index++)
    {
        if (s_ForwardedMessages[Index] == uMsg)
        {
            ForwardedWindowMessageEvent Forward = {};

            Forward.uidType = ForwardingWindowMessage();
            Forward.hWnd = hWnd;
            Forward.uMsg = uMsg;
            Forward.wParam = wParam;
            Forward.lParam = lParam;
            FireEvent(&Forward, true, false);
            if (Forward.fHandled)
                return Forward.lResult;
            return HWNDElement::WndProc(hWnd, uMsg, wParam, lParam);
        }
    }

    switch (uMsg)
    {
        case WM_DISPLAYCHANGE:
        {
            if (ShouldUsePerMonitorScaling())
                _UpdateScaleFactorAndMaybeFireScaleChangeEvent();
            break;
        }

        case WM_POWERBROADCAST:
        {
            POWERBROADCAST_SETTING* Setting = (POWERBROADCAST_SETTING*)lParam;

            if (wParam == PBT_POWERSETTINGCHANGE && Setting &&
                IsEqualGUID(Setting->PowerSetting, s_SessionDisplayStatus) &&
                Setting->DataLength == sizeof(DWORD))
            {
                MonitorPowerEvent PowerEvent = {};

                PowerEvent.uidType = MonitorPowerSettingsChange();
                PowerEvent.IsDisplayOff = (*(DWORD*)Setting->Data == 0);
                FireEvent(&PowerEvent, false, false);
            }
            break;
        }

        case s_ScaleChangeMsg:
        {
            if (wParam & 1)
            {
                if (ShouldUsePerMonitorScaling())
                {
                    _UpdateScaleFactorAndMaybeFireScaleChangeEvent();
                }
                else
                {
                    _UpdateScaleFactor();
                    _FireScaleChangeEvent();
                }
            }
            return 0;
        }
    }

    return HWNDElement::WndProc(hWnd, uMsg, wParam, lParam);
}

IClassInfo*
WINAPI
TouchHWNDElement::GetClassInfoPtr()
{
    return s_pClassInfo;
}

void
WINAPI
TouchHWNDElement::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
WINAPI
TouchHWNDElement::Register()
{
    return RosuiClassInfo<TouchHWNDElement, HWNDElement,
                          EmptyCreator<TouchHWNDElement>>::Register(ROSUI_GLOBAL_CLASS,
                                                                    L"TouchHWNDElement",
                                                                    properties,
                                                                    _countof(properties),
                                                                    TRUE);
}

UID
WINAPI
TouchHWNDElement::ForwardingWindowMessage()
{
    static const BYTE s_EventId = 0;
    return RosuiTouchEventId(&s_EventId);
}

UID
WINAPI
TouchHWNDElement::IHMNotify()
{
    static const BYTE s_EventId = 0;
    return RosuiTouchEventId(&s_EventId);
}

UID
WINAPI
TouchHWNDElement::MonitorPowerSettingsChange()
{
    static const BYTE s_EventId = 0;
    return RosuiTouchEventId(&s_EventId);
}

UID
WINAPI
TouchHWNDElement::ProcessingKeyboardNavigation()
{
    static const BYTE s_EventId = 0;
    return RosuiTouchEventId(&s_EventId);
}

UID
WINAPI
TouchHWNDElement::RichTooltipShowing()
{
    static const BYTE s_EventId = 0;
    return RosuiTouchEventId(&s_EventId);
}

UID
WINAPI
TouchHWNDElement::ScaleChanged()
{
    static const BYTE s_EventId = 0;
    return RosuiTouchEventId(&s_EventId);
}

UID
WINAPI
TouchHWNDElement::TextTooltipShowing()
{
    static const BYTE s_EventId = 0;
    return RosuiTouchEventId(&s_EventId);
}

UID
WINAPI
TouchHWNDElement::TooltipTimerStarting()
{
    static const BYTE s_EventId = 0;
    return RosuiTouchEventId(&s_EventId);
}

TouchHWNDElementFlags
TouchHWNDElement::GetFlags()
{
    Value* FlagsValue = GetValue(FlagsProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int Flags = 0;

    if (FlagsValue->GetType() == (int)ValueType::Int)
        Flags = FlagsValue->GetInt();

    FlagsValue->Release();
    return (TouchHWNDElementFlags)Flags;
}

/* Only the bits in Mask change */
HRESULT
TouchHWNDElement::SetFlags(
    _In_ TouchHWNDElementFlags Flags,
    _In_ TouchHWNDElementFlags Mask)
{
    int Merged = (GetFlags() & ~Mask) | (Flags & Mask);

    return SetValue(FlagsProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateInt(Merged));
}

bool
TouchHWNDElement::GetLightDismissIHM()
{
    Value* Read = GetValue(LightDismissIHMProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool Result = (Read->GetType() == (int)ValueType::Bool) && Read->GetBool();

    Read->Release();
    return Result;
}

HRESULT
TouchHWNDElement::SetLightDismissIHM(
    _In_ bool LightDismiss)
{
    return SetValue(LightDismissIHMProp, ROSUI_PROPERTY_VALUE_LOCAL,
                    Value::CreateBool(LightDismiss));
}

int
TouchHWNDElement::GetTooltipMaximumLineCount()
{
    Value* Read = GetValue(TooltipMaximumLineCountProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int Result = (Read->GetType() == (int)ValueType::Int) ? Read->GetInt() : 0;

    Read->Release();
    return Result;
}

HRESULT
TouchHWNDElement::SetTooltipMaximumLineCount(
    _In_ int LineCount)
{
    return SetValue(TooltipMaximumLineCountProp, ROSUI_PROPERTY_VALUE_LOCAL,
                    Value::CreateInt(LineCount));
}

/* The caller releases the returned value */
Value*
TouchHWNDElement::GetWindowAccessGradientColor()
{
    return GetValue(WindowAccessGradientColorProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
}

HRESULT
TouchHWNDElement::SetWindowAccessGradientColor(
    _In_ Value* Color)
{
    Color->AddRef();
    return SetValue(WindowAccessGradientColorProp, ROSUI_PROPERTY_VALUE_LOCAL, Color);
}

/* TODO: the touch keyboard (IHM) service is not implemented; it always reads as hidden */
HRESULT
TouchHWNDElement::DismissIHMAsync()
{
    return S_OK;
}

HRESULT
TouchHWNDElement::GetIHMRect(
    _Out_ RECT* KeyboardRect)
{
    SetRectEmpty(KeyboardRect);
    return E_FAIL;
}

IHMState
TouchHWNDElement::GetIHMState()
{
    return IHMState_Hidden;
}

HRESULT
TouchHWNDElement::RegisterForIHMChanges()
{
    return E_NOTIMPL;
}

void
TouchHWNDElement::UnregisterForIHMChanges()
{
}

/* Counted; the first registration asks for display on and off notifications */
HRESULT
TouchHWNDElement::RegisterForMonitorPowerChanges()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Get(this);

    if (State->PowerNotifyCount == 0)
    {
        State->PowerNotify = RosuiRegisterDisplayPowerNotify(GetHWND());
        if (!State->PowerNotify)
            return HRESULT_FROM_WIN32(GetLastError());
    }

    State->PowerNotifyCount++;
    return S_OK;
}

HRESULT
TouchHWNDElement::UnregisterForMonitorPowerChanges()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Get(this);

    if (State->PowerNotifyCount <= 0 || --State->PowerNotifyCount != 0)
        return S_OK;

    if (State->PowerNotify)
    {
        if (!RosuiUnregisterPowerNotify(State->PowerNotify))
            return HRESULT_FROM_WIN32(GetLastError());
        State->PowerNotify = NULL;
    }

    return S_OK;
}

bool
TouchHWNDElement::IsRegisteredForAnimationStatusChanges()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);

    return State && State->AnimationStatusCount != 0;
}

void
TouchHWNDElement::RegisterForAnimationStatusChanges()
{
    RosuiGetTouchHwndStates().Get(this)->AnimationStatusCount++;
}

void
TouchHWNDElement::UnregisterForAnimationStatusChanges()
{
    RosuiGetTouchHwndStates().Get(this)->AnimationStatusCount--;
}

HRESULT
TouchHWNDElement::HideTouchTooltip()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);

    if (!State || !State->Tooltip)
        return S_OK;

    return State->Tooltip->Hide();
}

/* Shows Content as a rich tooltip for the element that currently owns the tooltip */
HRESULT
TouchHWNDElement::ShowRichTooltip(
    _In_ TOUCHTOOLTIP_INPUT Input,
    _In_ TOUCHTOOLTIP_OPTION_FLAGS Options,
    _In_opt_ Element* Content)
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);
    HRESULT hr;

    if (!State || !State->TooltipTarget)
        return E_UNEXPECTED;

    hr = _EnsureTooltip();
    if (SUCCEEDED(hr))
        hr = State->Tooltip->SetOptions(Options);
    if (SUCCEEDED(hr))
        hr = State->Tooltip->SetRichTooltip(Content);
    if (SUCCEEDED(hr))
        hr = _ShowTooltipForElement(Input, State->TooltipTarget);

    return hr;
}

HRESULT
TouchHWNDElement::StartRichTooltipTimer(
    _In_ TOUCHTOOLTIP_INPUT Input)
{
    HRESULT hr = _EnsureTooltip();

    if (FAILED(hr))
        return hr;

    return RosuiGetTouchHwndStates().Get(this)->Tooltip->StartShowTimer(Input,
                                                                        TOUCHTOOLTIP_TYPE_RICH);
}

bool
TouchHWNDElement::ShouldUsePerMonitorScaling()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);

    return State && State->ScaleMonitor;
}

/* TODO: follow scale changes of Monitor once shcore can report them */
void
TouchHWNDElement::UsePerMonitorScaling(
    _In_opt_ HMONITOR Monitor)
{
    RosuiGetTouchHwndStates().Get(this)->ScaleMonitor = Monitor;
    _UpdateScaleFactor();
}

/* Focus rectangles also mark the focused touch button; access keys mark shortcut children */
void
TouchHWNDElement::_OnUIStateChanged(
    _In_ unsigned short OldState,
    _In_ unsigned short NewState)
{
    unsigned short Changed = OldState ^ NewState;

    InvalidateGadget(m_Gadget);

    if (Changed & UISF_HIDEFOCUS)
    {
        HGADGET Focus = GetGadgetFocus();

        if (Focus)
        {
            Element* Focused = (Element*)ElementFromGadget(Focus);

            InvalidateGadget(Focus);
            if (Focused && Focused->GetClassInfoW() &&
                Focused->GetClassInfoW()->IsSubclassOf(TouchButton::GetClassInfoPtr()))
            {
                ((TouchButton*)Focused)->SetShowKeyFocus(!(GetUIState() & UISF_HIDEFOCUS));
            }
        }
    }

    if (Changed & UISF_HIDEACCEL)
        _UpdateChildrenForAcceleratorDisplayChange(this);
}

void
TouchHWNDElement::_ClearTooltipState()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);
    Element* Target;

    if (!State)
        return;

    Target = State->TooltipTarget;
    State->TooltipTarget = NULL;
    if (Target && State->Listener)
        Target->RemoveListener(State->Listener);

    if (State->Tooltip)
        State->Tooltip->Hide();
}

void
TouchHWNDElement::_DestroyTooltip()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);

    if (!State || !State->Tooltip)
        return;

    State->Tooltip->Unadvise();
    State->Tooltip->Release();
    State->Tooltip = NULL;

    if (State->Sink)
    {
        State->Sink->Detach();
        State->Sink->Release();
        State->Sink = NULL;
    }
}

/* Keyboard cues stay hidden until the keyboard is used */
void
TouchHWNDElement::_HideFocusRect()
{
    if (!(GetUIState() & UISF_HIDEFOCUS))
        SendMessageW(GetHWND(), WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
}

HRESULT
TouchHWNDElement::_EnsureTooltip()
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Get(this);
    ITouchTooltip* Tooltip = NULL;
    RosuiTouchTooltipSink* Sink;
    HRESULT hr;

    if (State->Tooltip)
        return S_OK;

    hr = CreateTouchTooltip(GetHWND(), State->TooltipCreateFlags, IID_ITouchTooltip,
                            (void**)&Tooltip);
    if (FAILED(hr))
        return hr;

    Sink = new RosuiTouchTooltipSink(this);
    hr = Tooltip->Advise(Sink);
    if (FAILED(hr))
    {
        Sink->Detach();
        Sink->Release();
        Tooltip->Release();
        return hr;
    }

    State->Tooltip = Tooltip;
    State->Sink = Sink;
    return S_OK;
}

/*
 * Tooltips show for the foreground window unless AllowBackgroundTooltip is set. A new
 * target announces TooltipTimerStarting first; handling it keeps the show timer off.
 */
void
TouchHWNDElement::_SetActiveTooltipElement(
    _In_opt_ Element* Target,
    _In_ TOUCHTOOLTIP_INPUT Input)
{
    TouchHWNDElementFlags Flags = GetFlags();
    HWND Foreground = GetForegroundWindow();
    RosuiTouchHwndState* State;
    TouchTooltipEvent Starting = {};

    if (Flags & TouchHWNDElementFlags_DisableTooltips)
        return;

    if (!(Flags & TouchHWNDElementFlags_AllowBackgroundTooltip) &&
        Foreground != GetHWND() && !IsChild(Foreground, GetHWND()))
    {
        return;
    }

    State = RosuiGetTouchHwndStates().Get(this);
    if (State->TooltipTarget == Target)
        return;

    _ClearTooltipState();
    if (!Target || !State->Listener)
        return;

    if (FAILED(Target->AddListener(State->Listener)))
        return;
    State->TooltipTarget = Target;

    if (FAILED(_EnsureTooltip()))
        return;

    Starting.uidType = TooltipTimerStarting();
    Starting.Input = Input;
    Starting.UsesContentText = !Target->GetTooltip();
    Starting.Owner = this;
    Target->FireEvent(&Starting, true, false);

    if (!Starting.fHandled && State->Tooltip)
        State->Tooltip->StartShowTimer(Input, TOUCHTOOLTIP_TYPE_TEXT);
}

/*
 * The innermost element under Point that has a tooltip, staying below Source's parent. When
 * none has one, the element under the point itself if its text is cut off.
 */
Element*
TouchHWNDElement::_TargetElementFromEventInfo(
    _In_ Element* Source,
    _In_ const POINT* Point)
{
    HGADGET HitGadget = FindGadgetFromPoint(Source->m_Gadget, *Point, 2, NULL);
    Element* Hit = HitGadget ? (Element*)ElementFromGadget(HitGadget) : NULL;
    Element* Boundary = Source->GetParent();
    Element* Walk;

    for (Walk = Hit; Walk && Walk != Boundary; Walk = Walk->GetParent())
    {
        if (Walk->GetTooltip())
            return Walk;
    }

    return _IsElementContentTruncated(Hit) ? Hit : NULL;
}

void
TouchHWNDElement::_OnTooltipTimerFired(
    _In_ TOUCHTOOLTIP_INPUT Input,
    _In_ TOUCHTOOLTIP_TYPE Type)
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Find(this);
    Element* Target = State ? State->TooltipTarget : NULL;
    TouchTooltipEvent Showing = {};
    Value* TextValue = NULL;
    const wchar_t* Text;

    if (!Target || !State->Tooltip)
        return;

    Showing.Input = Input;
    Showing.UsesContentText = !Target->GetTooltip();
    Showing.Owner = this;

    if (Type == TOUCHTOOLTIP_TYPE_RICH)
    {
        Showing.uidType = RichTooltipShowing();
        Target->FireEvent(&Showing, true, false);
        return;
    }

    /* Elements without a tooltip only get here when their content is truncated */
    if (Showing.UsesContentText)
        Text = Target->GetContentStringAsDisplayed(&TextValue);
    else
        Text = Target->GetAccDesc(&TextValue);

    if (Text && *Text &&
        SUCCEEDED(State->Tooltip->SetTextWithMaxLines((LPCWSTR)Text,
                                                      GetTooltipMaximumLineCount())) &&
        SUCCEEDED(State->Tooltip->SetOptions(TOUCHTOOLTIP_OPTION_NONE)))
    {
        Showing.uidType = TextTooltipShowing();
        Target->FireEvent(&Showing, true, false);
        _ShowTooltipForElement(Input, Target);
    }

    if (TextValue)
        TextValue->Release();
}

/* Pointer input places the tooltip at the pointer, otherwise it goes beside Target */
HRESULT
TouchHWNDElement::_ShowTooltipForElement(
    _In_ TOUCHTOOLTIP_INPUT Input,
    _In_ Element* Target)
{
    RosuiTouchHwndState* State = RosuiGetTouchHwndStates().Get(this);
    RECT Bounds = {};
    HRESULT hr;

    if (!State->Tooltip)
        return E_UNEXPECTED;

    /* TODO: touch input places the tooltip at the touch point once pointer input exists */
    if (Input == TOUCHTOOLTIP_INPUT_MOUSE)
        return State->Tooltip->ShowNearMousePoint(&State->LastMousePoint,
                                                  TOUCHTOOLTIP_PLACEMENT_ABOVE);

    hr = Target->GetRootRelativeBounds(&Bounds);
    if (FAILED(hr))
        return hr;

    return State->Tooltip->Show(Input, &Bounds, TOUCHTOOLTIP_PLACEMENT_ABOVE);
}

/* Stores the scale in percent in ScaleFactor and returns it */
int
TouchHWNDElement::_UpdateScaleFactor()
{
    int Scale = RosuiSystemScalePercent();

    SetValue(ScaleFactorProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateInt(Scale));
    return Scale;
}

void
TouchHWNDElement::_UpdateScaleFactorAndMaybeFireScaleChangeEvent()
{
    Value* Current = GetValue(ScaleFactorProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int OldScale = (Current->GetType() == (int)ValueType::Int) ? Current->GetInt() : 0;

    Current->Release();
    if (OldScale != _UpdateScaleFactor())
        _FireScaleChangeEvent();
}

void
TouchHWNDElement::_FireScaleChangeEvent()
{
    Event ScaleEvent = {};

    ScaleEvent.uidType = ScaleChanged();
    FireEvent(&ScaleEvent, false, false);
}

/* Elements drawing an access key underline repaint when access keys show or hide */
void
TouchHWNDElement::_UpdateChildrenForAcceleratorDisplayChange(
    _In_ Element* Start)
{
    DynamicArray<Element*, 0>* Children;
    Value* ChildrenValue = NULL;
    UINT Index;

    if (Start->GetShortcut() && Start->m_Gadget)
        InvalidateGadget(Start->m_Gadget);

    Children = Start->GetChildren(&ChildrenValue);
    for (Index = 0; Children && Index < Children->GetSize(); Index++)
        _UpdateChildrenForAcceleratorDisplayChange(Children->GetItem(Index));

    if (ChildrenValue)
        ChildrenValue->Release();
}

bool
WINAPI
TouchHWNDElement::_IsElementContentTruncated(
    _In_opt_ Element* Target)
{
    if (!Target || !Target->GetClassInfoW() ||
        !Target->GetClassInfoW()->IsSubclassOf(RichText::GetClassInfoPtr()))
    {
        return false;
    }

    return ((RichText*)Target)->GetTrimmedLineCount() != 0;
}

} // namespace DirectUI

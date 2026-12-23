/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Touch tooltip window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <algorithm>
#include <new>

#define TOUCHTOOLTIP_CLASS_NAME L"Touch Tooltip Window"
#define TOUCHTOOLTIP_WINDOW_TITLE L"Tooltip"

/* Windows also sets WS_EX_NOREDIRECTIONBITMAP and draws through DirectComposition; this one paints with GDI */
#define TOUCHTOOLTIP_EX_STYLE \
    (WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT | WS_EX_TOPMOST)

#define TOUCHTOOLTIP_TIMER_SHOW 1
#define TOUCHTOOLTIP_TIMER_HIDE 2
#define TOUCHTOOLTIP_TIMER_RESHOW 3
#define TOUCHTOOLTIP_RESHOW_WINDOW 200

/* Sizes in relative pixels */
#define TOUCHTOOLTIP_TEXT_MAX_WIDTH 380
#define TOUCHTOOLTIP_BORDER 2
#define TOUCHTOOLTIP_PAD_SIDE 10
#define TOUCHTOOLTIP_PAD_TOP 6
#define TOUCHTOOLTIP_PAD_BOTTOM 7
#define TOUCHTOOLTIP_MOUSE_EXTENT 20
#define TOUCHTOOLTIP_TOUCH_EXTENT 90
#define TOUCHTOOLTIP_TOUCH_SHIFT (-5)
#define TOUCHTOOLTIP_TOUCH_GAP 32
#define TOUCHTOOLTIP_INPUT_GAP 12
#define TOUCHTOOLTIP_DEFAULT_OFFSET 12

/* Screen pixels kept free at the constraint edges */
#define TOUCHTOOLTIP_EDGE_MARGIN 5

#define TOUCHTOOLTIP_TEXT_POINTS 9
#define TOUCHTOOLTIP_SLIDER_POINTS 11

/* Value Windows stores in the UIA_WindowPatternEnabled property */
#define TOUCHTOOLTIP_UIA_WINDOW_PATTERN 2

#ifndef SPI_GETMESSAGEDURATION
#define SPI_GETMESSAGEDURATION 0x2016
#endif

/* Fixed sides used by the placement search */
enum TOUCHTOOLTIP_SIDE
{
    TouchTooltipSideAbove = 1,
    TouchTooltipSideBelow = 2,
    TouchTooltipSideLeft = 3,
    TouchTooltipSideRight = 4
};

static const PROPERTYID TouchTooltipIsControlElementProperty = 30016;

typedef struct _TOUCHTOOLTIP_DELAY_SOURCE
{
    UINT SpiAction;
    int Fallback;
    float Scale;
} TOUCHTOOLTIP_DELAY_SOURCE;

static const TOUCHTOOLTIP_DELAY_SOURCE TouchTooltipShowSource = { SPI_GETMOUSEHOVERTIME, 400, 1.0f };
static const TOUCHTOOLTIP_DELAY_SOURCE TouchTooltipHideSource = { SPI_GETMESSAGEDURATION, 5, 1000.0f };

/* Multipliers by tooltip type, then by input. A negative one means no timer. */
static const float TouchTooltipShowFactors[2][4] =
{
    { -1.0f, 2.0f, 2.0f, 1.0f },
    { -1.0f, 2.5f, 2.5f, 3.0f }
};

static const float TouchTooltipReshowFactors[2][4] =
{
    { -1.0f, 2.0f, 1.5f, 0.0f },
    { -1.0f, 2.5f, 2.0f, 1.0f }
};

static const float TouchTooltipHideFactors[2][4] =
{
    { -1.0f, 1.0f, 1.0f, -1.0f },
    { -1.0f, 3.0f, 3.0f, -1.0f }
};

/* Returns the delay in milliseconds, or -1 when no timer should run */
static
int
TouchTooltipGetDelay(
    _In_ const TOUCHTOOLTIP_DELAY_SOURCE* Source,
    _In_ const float (*Factors)[4],
    _In_ TOUCHTOOLTIP_TYPE Type,
    _In_ TOUCHTOOLTIP_INPUT Input)
{
    float Factor;
    int Value = 0;

    if ((UINT)Type > TOUCHTOOLTIP_TYPE_RICH || (UINT)Input > TOUCHTOOLTIP_INPUT_TOUCH)
        return -1;

    Factor = Factors[Type][Input];
    if (Factor < 0.0f)
        return -1;

    if (!SystemParametersInfoW(Source->SpiAction, 0, &Value, 0))
        Value = Source->Fallback;

    return (int)((float)Value * Source->Scale * Factor);
}

static
int
TouchTooltipWidth(
    _In_ const RECT* Rect)
{
    return Rect->right - Rect->left;
}

static
int
TouchTooltipHeight(
    _In_ const RECT* Rect)
{
    return Rect->bottom - Rect->top;
}

/* Space next to Target on Side, as width and height */
static
SIZE
TouchTooltipRoomOnSide(
    _In_ const RECT* Target,
    _In_ int Side,
    _In_ const RECT* Bounds)
{
    SIZE Room;

    switch (Side)
    {
        case TouchTooltipSideBelow:
            Room.cx = TouchTooltipWidth(Bounds);
            Room.cy = Bounds->bottom - Target->bottom;
            break;

        case TouchTooltipSideLeft:
            Room.cx = Target->left - Bounds->left;
            Room.cy = TouchTooltipHeight(Bounds);
            break;

        case TouchTooltipSideRight:
            Room.cx = Bounds->right - Target->right;
            Room.cy = TouchTooltipHeight(Bounds);
            break;

        default:
            Room.cx = TouchTooltipWidth(Bounds);
            Room.cy = Target->top - Bounds->top;
            break;
    }

    return Room;
}

static
BOOL
TouchTooltipFitsOnSide(
    _In_ const RECT* Target,
    _In_ const RECT* Box,
    _In_ int Side,
    _In_ const RECT* Bounds)
{
    SIZE Room = TouchTooltipRoomOnSide(Target, Side, Bounds);

    return Room.cx >= TouchTooltipWidth(Box) && Room.cy >= TouchTooltipHeight(Box);
}

static
VOID
TouchTooltipCenterHorizontally(
    _Inout_ RECT* Box,
    _In_ const RECT* Target)
{
    OffsetRect(Box, (Target->left + Target->right - Box->left - Box->right) / 2, 0);
}

static
VOID
TouchTooltipCenterVertically(
    _Inout_ RECT* Box,
    _In_ const RECT* Target)
{
    OffsetRect(Box, 0, (Target->top + Target->bottom - Box->top - Box->bottom) / 2);
}

/* Moves Box inside Bounds, left and top edges first */
static
VOID
TouchTooltipKeepInside(
    _Inout_ RECT* Box,
    _In_ const RECT* Bounds)
{
    if (Box->left < Bounds->left)
        OffsetRect(Box, Bounds->left - Box->left, 0);
    else if (Box->right > Bounds->right)
        OffsetRect(Box, Bounds->right - Box->right, 0);

    if (Box->top < Bounds->top)
        OffsetRect(Box, 0, Bounds->top - Box->top);
    else if (Box->bottom > Bounds->bottom)
        OffsetRect(Box, 0, Bounds->bottom - Box->bottom);
}

/* Puts Box against Side of Target, centered along that side, then inside Bounds */
static
RECT
TouchTooltipPlaceOnSide(
    _In_ const RECT* Target,
    _In_ const RECT* Box,
    _In_ int Side,
    _In_ const RECT* Bounds)
{
    RECT Result = *Box;

    switch (Side)
    {
        case TouchTooltipSideBelow:
            OffsetRect(&Result, 0, Target->bottom - Result.top);
            TouchTooltipCenterHorizontally(&Result, Target);
            break;

        case TouchTooltipSideLeft:
            OffsetRect(&Result, Target->left - Result.right, 0);
            TouchTooltipCenterVertically(&Result, Target);
            break;

        case TouchTooltipSideRight:
            OffsetRect(&Result, Target->right - Result.left, 0);
            TouchTooltipCenterVertically(&Result, Target);
            break;

        default:
            OffsetRect(&Result, 0, Target->top - Result.bottom);
            TouchTooltipCenterHorizontally(&Result, Target);
            break;
    }

    if (Result.left > Result.right || Result.top > Result.bottom ||
        Result.left < Bounds->left || Result.right > Bounds->right ||
        Result.top < Bounds->top || Result.bottom > Bounds->bottom)
    {
        TouchTooltipKeepInside(&Result, Bounds);
    }

    return Result;
}

/* Picks the side for a box of Size next to Target: the preferred one, its opposite, then the two across */
static
RECT
TouchTooltipFindPosition(
    _In_ const RECT* Constraint,
    _In_ const SIZE* Size,
    _In_ const RECT* Target,
    _In_ int Preferred)
{
    RECT Bounds = *Constraint;
    RECT Box;
    RECT Result;
    int Candidates[3];
    BOOL Vertical;
    UINT Index;

    InflateRect(&Bounds, -TOUCHTOOLTIP_EDGE_MARGIN, -TOUCHTOOLTIP_EDGE_MARGIN);
    SetRect(&Box, 0, 0, std::min<LONG>(Size->cx, TouchTooltipWidth(&Bounds)),
            std::min<LONG>(Size->cy, TouchTooltipHeight(&Bounds)));

    if (TouchTooltipFitsOnSide(Target, &Box, Preferred, &Bounds))
        return TouchTooltipPlaceOnSide(Target, &Box, Preferred, &Bounds);

    Vertical = (Preferred == TouchTooltipSideAbove || Preferred == TouchTooltipSideBelow);
    if (Vertical)
    {
        BOOL MenusRight = TRUE;

        if (!SystemParametersInfoW(SPI_GETMENUDROPALIGNMENT, 0, &MenusRight, 0))
            MenusRight = TRUE;

        Candidates[0] = (Preferred == TouchTooltipSideAbove) ? TouchTooltipSideBelow : TouchTooltipSideAbove;
        Candidates[1] = MenusRight ? TouchTooltipSideRight : TouchTooltipSideLeft;
        Candidates[2] = MenusRight ? TouchTooltipSideLeft : TouchTooltipSideRight;
    }
    else
    {
        Candidates[0] = (Preferred == TouchTooltipSideLeft) ? TouchTooltipSideRight : TouchTooltipSideLeft;
        Candidates[1] = TouchTooltipSideAbove;
        Candidates[2] = TouchTooltipSideBelow;
    }

    for (Index = 0; Index < ARRAYSIZE(Candidates); Index++)
    {
        if (TouchTooltipFitsOnSide(Target, &Box, Candidates[Index], &Bounds))
            return TouchTooltipPlaceOnSide(Target, &Box, Candidates[Index], &Bounds);
    }

    /* Nothing fits: pin to the bounds edge on the preferred side */
    Result = Box;
    switch (Preferred)
    {
        case TouchTooltipSideBelow:
            OffsetRect(&Result, 0, Bounds.bottom - Result.bottom);
            TouchTooltipCenterHorizontally(&Result, Target);
            break;

        case TouchTooltipSideLeft:
            OffsetRect(&Result, Bounds.left - Result.left, 0);
            TouchTooltipCenterVertically(&Result, Target);
            break;

        case TouchTooltipSideRight:
            OffsetRect(&Result, Bounds.right - Result.right, 0);
            TouchTooltipCenterVertically(&Result, Target);
            break;

        default:
            OffsetRect(&Result, 0, Bounds.top - Result.top);
            TouchTooltipCenterHorizontally(&Result, Target);
            break;
    }

    TouchTooltipKeepInside(&Result, &Bounds);
    return Result;
}

namespace DirectUI
{

class TouchTooltip;

/* Thread hooks belong to one tooltip at a time */
static CRITICAL_SECTION TouchTooltipHookLock;
static volatile LONG TouchTooltipHookLockState;
static TouchTooltip* TouchTooltipHookOwner;
static HWND TouchTooltipHookWindow;
static HHOOK TouchTooltipKeyboardHook;
static HHOOK TouchTooltipMouseHook;

static
VOID
TouchTooltipAcquireHookLock()
{
    if (InterlockedCompareExchange(&TouchTooltipHookLockState, 2, 2) != 2)
    {
        if (InterlockedCompareExchange(&TouchTooltipHookLockState, 1, 0) == 0)
        {
            InitializeCriticalSection(&TouchTooltipHookLock);
            InterlockedExchange(&TouchTooltipHookLockState, 2);
        }
        else
        {
            while (InterlockedCompareExchange(&TouchTooltipHookLockState, 2, 2) != 2)
                Sleep(0);
        }
    }

    EnterCriticalSection(&TouchTooltipHookLock);
}

static
VOID
TouchTooltipReleaseHookLock()
{
    LeaveCriticalSection(&TouchTooltipHookLock);
}

/* Must be called with the hook lock held */
static
VOID
TouchTooltipClearHooks()
{
    if (TouchTooltipKeyboardHook)
    {
        UnhookWindowsHookEx(TouchTooltipKeyboardHook);
        TouchTooltipKeyboardHook = NULL;
    }

    if (TouchTooltipMouseHook)
    {
        UnhookWindowsHookEx(TouchTooltipMouseHook);
        TouchTooltipMouseHook = NULL;
    }

    TouchTooltipHookWindow = NULL;
    TouchTooltipHookOwner = NULL;
}

/* UIA root for the tooltip window; it only marks the window as not being a control */
class TouchTooltipProxy : public IRawElementProviderSimple
{
public:
    TouchTooltipProxy(
        _In_ HWND Window) :
        m_RefCount(1),
        m_Window(Window)
    {
    }

    STDMETHODIMP
    QueryInterface(
        _In_ REFIID Riid,
        _Outptr_ void** Object) override
    {
        if (!Object)
            return E_POINTER;

        *Object = NULL;
        if (!IsEqualIID(Riid, IID_IUnknown) && !IsEqualIID(Riid, IID_IRawElementProviderSimple))
            return E_NOINTERFACE;

        *Object = static_cast<IRawElementProviderSimple*>(this);
        AddRef();
        return S_OK;
    }

    STDMETHODIMP_(ULONG)
    AddRef() override
    {
        return InterlockedIncrement(&m_RefCount);
    }

    STDMETHODIMP_(ULONG)
    Release() override
    {
        LONG RefCount = InterlockedDecrement(&m_RefCount);

        if (!RefCount)
            delete this;
        return RefCount;
    }

    STDMETHODIMP
    get_ProviderOptions(
        _Out_ ProviderOptions* Options) override
    {
        *Options = (ProviderOptions)(ProviderOptions_ServerSideProvider | ProviderOptions_OverrideProvider |
                                     ProviderOptions_UseComThreading);
        return S_OK;
    }

    STDMETHODIMP
    GetPatternProvider(
        _In_ PATTERNID PatternId,
        _Outptr_result_maybenull_ IUnknown** Provider) override
    {
        *Provider = NULL;
        return S_OK;
    }

    STDMETHODIMP
    GetPropertyValue(
        _In_ PROPERTYID PropertyId,
        _Out_ VARIANT* Value) override
    {
        VariantInit(Value);
        if (PropertyId == TouchTooltipIsControlElementProperty)
        {
            V_VT(Value) = VT_BOOL;
            V_BOOL(Value) = VARIANT_FALSE;
        }
        return S_OK;
    }

    STDMETHODIMP
    get_HostRawElementProvider(
        _Outptr_result_maybenull_ IRawElementProviderSimple** Provider) override
    {
        if (Schema::UiaHostProviderFromHwnd)
            return Schema::UiaHostProviderFromHwnd(m_Window, Provider);

        *Provider = NULL;
        return S_OK;
    }

private:
    virtual ~TouchTooltipProxy()
    {
    }

    LONG m_RefCount;
    HWND m_Window;
};

class TouchTooltip : public ITouchTooltip
{
public:
    TouchTooltip(
        _In_opt_ HWND Owner,
        _In_ TOUCHTOOLTIP_CREATE_FLAGS Flags);

    HRESULT InitializeWindow();

    /* IUnknown */
    STDMETHODIMP QueryInterface(_In_ REFIID Riid, _Outptr_ void** Object) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    /* ITouchTooltip */
    STDMETHODIMP SetText(_In_opt_ LPCWSTR Text) override;
    STDMETHODIMP SetTextWithMaxLines(_In_opt_ LPCWSTR Text, _In_ UINT MaxLines) override;
    STDMETHODIMP SetRichTooltip(_In_opt_ Element* Content) override;
    STDMETHODIMP GetOptions(_Out_ TOUCHTOOLTIP_OPTION_FLAGS* Options) override;
    STDMETHODIMP SetOptions(_In_ TOUCHTOOLTIP_OPTION_FLAGS Options) override;
    STDMETHODIMP SetDirection(_In_ TOUCHTOOLTIP_LAYOUT_DIRECTION Direction) override;
    STDMETHODIMP SetProgrammaticOffset(_In_ int Offset) override;
    STDMETHODIMP StartShowTimer(_In_ TOUCHTOOLTIP_INPUT Input, _In_ TOUCHTOOLTIP_TYPE Type) override;
    STDMETHODIMP Show(_In_ TOUCHTOOLTIP_INPUT Input, _In_ const RECT* Target,
                      _In_ TOUCHTOOLTIP_PLACEMENT Placement) override;
    STDMETHODIMP ShowNearTouchPoint(_In_ const POINT* Point, _In_ TOUCHTOOLTIP_PLACEMENT Placement) override;
    STDMETHODIMP ShowNearMousePoint(_In_ const POINT* Point, _In_ TOUCHTOOLTIP_PLACEMENT Placement) override;
    STDMETHODIMP Hide() override;
    STDMETHODIMP IsVisible() override;
    STDMETHODIMP Advise(_In_opt_ ITouchTooltipEventSink* Sink) override;
    STDMETHODIMP Unadvise() override;

    static LRESULT CALLBACK WindowProc(_In_ HWND Window, _In_ UINT Message, _In_ WPARAM WParam,
                                       _In_ LPARAM LParam);
    static LRESULT CALLBACK KeyboardHookProc(_In_ int Code, _In_ WPARAM WParam, _In_ LPARAM LParam);
    static LRESULT CALLBACK MouseHookProc(_In_ int Code, _In_ WPARAM WParam, _In_ LPARAM LParam);

private:
    virtual ~TouchTooltip();

    HRESULT OnMessage(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam, _Out_ LRESULT* Result);
    HRESULT ShowWorker(_In_ TOUCHTOOLTIP_INPUT Input, _In_ const RECT* Target,
                       _In_ TOUCHTOOLTIP_PLACEMENT Placement);
    VOID DoPositioning(_In_ const SIZE* Size, _In_ TOUCHTOOLTIP_INPUT Input, _In_ const RECT* Target,
                       _In_ TOUCHTOOLTIP_PLACEMENT Placement);
    VOID ContentChanged();
    RECT GetConstraint();
    VOID UpdateScaleFactor();
    int ScaleRelativePixels(_In_ int Value);
    VOID EnsureHooksEnabled();
    VOID DisableHooks();
    HFONT GetCurrentFont();
    UINT GetTextFormat();
    RECT GetPadding(_In_ HFONT Font);
    SIZE MeasureText(_In_ HDC Dc, _In_ int MaxWidth);
    SIZE GetDesiredSize();
    VOID Paint(_In_ HDC Dc);
    VOID DropContent();

    LONG m_RefCount;
    HWND m_Window;
    HWND m_Owner;
    HWND m_RootWindow;
    TOUCHTOOLTIP_CREATE_FLAGS m_CreateFlags;
    TOUCHTOOLTIP_OPTION_FLAGS m_Options;
    TOUCHTOOLTIP_LAYOUT_DIRECTION m_Direction;
    TOUCHTOOLTIP_INPUT m_Input;
    TOUCHTOOLTIP_TYPE m_Type;
    TOUCHTOOLTIP_PLACEMENT m_Placement;
    int m_ProgrammaticOffset;
    int m_ScaleFactor;
    int m_MaxWidth;
    BOOL m_Visible;
    BOOL m_Reshow;
    BOOL m_FromShow;
    BOOL m_HasText;
    RECT m_Target;
    RECT m_ScreenTarget;
    LPWSTR m_Text;
    UINT m_MaxLines;
    Element* m_RichContent;
    HFONT m_TextFont;
    HFONT m_SliderFont;
    ITouchTooltipEventSink* m_Sink;
    IRawElementProviderSimple* m_Proxy;
};

TouchTooltip::TouchTooltip(
    _In_opt_ HWND Owner,
    _In_ TOUCHTOOLTIP_CREATE_FLAGS Flags) :
    m_RefCount(1),
    m_Window(NULL),
    m_Owner(Owner),
    m_RootWindow(GetAncestor(Owner, GA_ROOT)),
    m_CreateFlags(Flags),
    m_Options(TOUCHTOOLTIP_OPTION_NONE),
    m_Direction(TOUCHTOOLTIP_LAYOUT_DIRECTION_DEFAULT),
    m_Input(TOUCHTOOLTIP_INPUT_PROGRAMMATIC),
    m_Type(TOUCHTOOLTIP_TYPE_TEXT),
    m_Placement(TOUCHTOOLTIP_PLACEMENT_ABOVE),
    m_ProgrammaticOffset(TOUCHTOOLTIP_DEFAULT_OFFSET),
    m_ScaleFactor(100),
    m_MaxWidth(0),
    m_Visible(FALSE),
    m_Reshow(FALSE),
    m_FromShow(TRUE),
    m_HasText(FALSE),
    m_Text(NULL),
    m_MaxLines(0),
    m_RichContent(NULL),
    m_TextFont(NULL),
    m_SliderFont(NULL),
    m_Sink(NULL),
    m_Proxy(NULL)
{
    SetRectEmpty(&m_Target);
    SetRectEmpty(&m_ScreenTarget);
}

TouchTooltip::~TouchTooltip()
{
    Hide();

    if (m_Window)
    {
        RemovePropW(m_Window, L"UIA_WindowPatternEnabled");
        SetWindowLongPtrW(m_Window, GWLP_USERDATA, 0);
        DestroyWindow(m_Window);
        m_Window = NULL;
    }

    DropContent();

    if (m_TextFont)
        DeleteObject(m_TextFont);
    if (m_SliderFont)
        DeleteObject(m_SliderFont);
    if (m_Proxy)
        m_Proxy->Release();
    if (m_Sink)
        m_Sink->Release();
}

HRESULT
TouchTooltip::InitializeWindow()
{
    WNDCLASSEXW WindowClass;
    HRESULT hr;

    ZeroMemory(&WindowClass, sizeof(WindowClass));
    WindowClass.cbSize = sizeof(WindowClass);
    WindowClass.style = CS_HREDRAW | CS_VREDRAW;
    WindowClass.lpfnWndProc = DefWindowProcW;
    WindowClass.hInstance = (HINSTANCE)&__ImageBase;
    WindowClass.lpszClassName = TOUCHTOOLTIP_CLASS_NAME;
    RegisterClassExW(&WindowClass);

    m_Window = CreateWindowExW(TOUCHTOOLTIP_EX_STYLE, TOUCHTOOLTIP_CLASS_NAME, TOUCHTOOLTIP_WINDOW_TITLE,
                               WS_POPUP, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                               m_Owner, NULL, (HINSTANCE)&__ImageBase, NULL);
    if (!m_Window)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        return FAILED(hr) ? hr : E_FAIL;
    }

    SetWindowLongPtrW(m_Window, GWLP_USERDATA, (LONG_PTR)this);
    SetWindowLongPtrW(m_Window, GWLP_WNDPROC, (LONG_PTR)&TouchTooltip::WindowProc);
    SetPropW(m_Window, L"UIA_WindowPatternEnabled", (HANDLE)TOUCHTOOLTIP_UIA_WINDOW_PATTERN);

    if (!SetLayeredWindowAttributes(m_Window, 0, 255, LWA_ALPHA))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        if (FAILED(hr))
            return hr;
    }

    return S_OK;
}

STDMETHODIMP
TouchTooltip::QueryInterface(
    _In_ REFIID Riid,
    _Outptr_ void** Object)
{
    *Object = NULL;
    if (!IsEqualIID(Riid, IID_IUnknown) && !IsEqualIID(Riid, IID_ITouchTooltip))
        return E_NOINTERFACE;

    *Object = static_cast<ITouchTooltip*>(this);
    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG)
TouchTooltip::AddRef()
{
    return InterlockedIncrement(&m_RefCount);
}

STDMETHODIMP_(ULONG)
TouchTooltip::Release()
{
    LONG RefCount = InterlockedDecrement(&m_RefCount);

    if (!RefCount)
        delete this;
    return RefCount;
}

STDMETHODIMP
TouchTooltip::SetText(
    _In_opt_ LPCWSTR Text)
{
    return SetTextWithMaxLines(Text, 0);
}

STDMETHODIMP
TouchTooltip::SetTextWithMaxLines(
    _In_opt_ LPCWSTR Text,
    _In_ UINT MaxLines)
{
    LPWSTR Copy = NULL;

    if (!m_Window)
        return E_UNEXPECTED;

    /* Switching from rich content to text replaces the content, which is refused while shown */
    if (!m_HasText)
    {
        if (m_Visible)
            return E_UNEXPECTED;

        DropContent();
        m_HasText = TRUE;
        m_Type = TOUCHTOOLTIP_TYPE_TEXT;
        m_MaxWidth = ScaleRelativePixels(TOUCHTOOLTIP_TEXT_MAX_WIDTH);
    }

    if (Text)
    {
        SIZE_T Bytes = (wcslen(Text) + 1) * sizeof(*Text);

        Copy = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, Bytes);
        if (!Copy)
            return E_OUTOFMEMORY;
        CopyMemory(Copy, Text, Bytes);
    }

    if (m_Text)
        HeapFree(GetProcessHeap(), 0, m_Text);
    m_Text = Copy;
    m_MaxLines = MaxLines;

    ContentChanged();
    return S_OK;
}

STDMETHODIMP
TouchTooltip::SetRichTooltip(
    _In_opt_ Element* Content)
{
    if (!m_Window || m_Visible)
        return E_UNEXPECTED;

    DropContent();
    m_Type = TOUCHTOOLTIP_TYPE_RICH;
    m_MaxWidth = INT_MAX;
    m_RichContent = Content;

    ContentChanged();
    return S_OK;
}

STDMETHODIMP
TouchTooltip::GetOptions(
    _Out_ TOUCHTOOLTIP_OPTION_FLAGS* Options)
{
    *Options = m_Options;
    return S_OK;
}

STDMETHODIMP
TouchTooltip::SetOptions(
    _In_ TOUCHTOOLTIP_OPTION_FLAGS Options)
{
    m_Options = Options;
    if (m_HasText)
        ContentChanged();
    return S_OK;
}

STDMETHODIMP
TouchTooltip::SetDirection(
    _In_ TOUCHTOOLTIP_LAYOUT_DIRECTION Direction)
{
    if (!m_Window)
        return E_UNEXPECTED;

    if ((UINT)Direction > TOUCHTOOLTIP_LAYOUT_DIRECTION_RTL)
        return E_INVALIDARG;

    m_Direction = Direction;
    InvalidateRect(m_Window, NULL, TRUE);
    return S_OK;
}

STDMETHODIMP
TouchTooltip::SetProgrammaticOffset(
    _In_ int Offset)
{
    m_ProgrammaticOffset = Offset;
    return S_OK;
}

STDMETHODIMP
TouchTooltip::StartShowTimer(
    _In_ TOUCHTOOLTIP_INPUT Input,
    _In_ TOUCHTOOLTIP_TYPE Type)
{
    BOOL IsReshow = m_Reshow;
    int Delay;

    m_Input = Input;
    m_Type = Type;

    Delay = TouchTooltipGetDelay(&TouchTooltipShowSource,
                                 IsReshow ? TouchTooltipReshowFactors : TouchTooltipShowFactors,
                                 Type, Input);
    if (Delay > 0)
    {
        EnsureHooksEnabled();
        SetTimer(m_Window, TOUCHTOOLTIP_TIMER_SHOW, Delay, NULL);
    }
    else if (Delay == 0 && m_Sink)
    {
        /* No delay: the owner shows the tooltip right away */
        EnsureHooksEnabled();
        m_Sink->OnShowTimer(m_Input, m_Type, IsReshow);
    }

    return S_OK;
}

STDMETHODIMP
TouchTooltip::Show(
    _In_ TOUCHTOOLTIP_INPUT Input,
    _In_ const RECT* Target,
    _In_ TOUCHTOOLTIP_PLACEMENT Placement)
{
    UpdateScaleFactor();
    m_FromShow = TRUE;
    return ShowWorker(Input, Target, Placement);
}

STDMETHODIMP
TouchTooltip::ShowNearTouchPoint(
    _In_ const POINT* Point,
    _In_ TOUCHTOOLTIP_PLACEMENT Placement)
{
    int Half;
    int Shift;
    RECT Target;

    UpdateScaleFactor();

    /* A finger sized square around the point, raised a little */
    Half = ScaleRelativePixels(TOUCHTOOLTIP_TOUCH_EXTENT) / 2;
    Shift = ScaleRelativePixels(TOUCHTOOLTIP_TOUCH_SHIFT);
    SetRect(&Target, Point->x - Half, Point->y + Shift - Half, Point->x + Half, Point->y + Shift + Half);

    m_FromShow = FALSE;
    return ShowWorker(TOUCHTOOLTIP_INPUT_TOUCH, &Target, Placement);
}

STDMETHODIMP
TouchTooltip::ShowNearMousePoint(
    _In_ const POINT* Point,
    _In_ TOUCHTOOLTIP_PLACEMENT Placement)
{
    int Extent;
    RECT Target;

    UpdateScaleFactor();

    Extent = ScaleRelativePixels(TOUCHTOOLTIP_MOUSE_EXTENT);
    SetRect(&Target, Point->x - Extent, Point->y - Extent, Point->x + Extent, Point->y + Extent);

    m_FromShow = FALSE;
    return ShowWorker(TOUCHTOOLTIP_INPUT_MOUSE, &Target, Placement);
}

STDMETHODIMP
TouchTooltip::Hide()
{
    KillTimer(m_Window, TOUCHTOOLTIP_TIMER_SHOW);
    KillTimer(m_Window, TOUCHTOOLTIP_TIMER_HIDE);

    if (m_Visible && m_Window)
    {
        ShowWindow(m_Window, SW_HIDE);
        m_Visible = FALSE;

        if (m_Sink)
            m_Sink->OnHide();

        /* A show soon after this uses the shorter reshow delays */
        m_Reshow = TRUE;
        SetTimer(m_Window, TOUCHTOOLTIP_TIMER_RESHOW, TOUCHTOOLTIP_RESHOW_WINDOW, NULL);
    }

    DisableHooks();
    return S_OK;
}

STDMETHODIMP
TouchTooltip::IsVisible()
{
    return m_Visible ? S_OK : S_FALSE;
}

STDMETHODIMP
TouchTooltip::Advise(
    _In_opt_ ITouchTooltipEventSink* Sink)
{
    if (Sink)
        Sink->AddRef();
    if (m_Sink)
        m_Sink->Release();
    m_Sink = Sink;
    return S_OK;
}

STDMETHODIMP
TouchTooltip::Unadvise()
{
    if (m_Sink)
        m_Sink->Release();
    m_Sink = NULL;
    return S_OK;
}

LRESULT
CALLBACK
TouchTooltip::WindowProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    TouchTooltip* Tooltip = (TouchTooltip*)GetWindowLongPtrW(Window, GWLP_USERDATA);
    LRESULT Result = 0;

    if (Tooltip && Tooltip->OnMessage(Message, WParam, LParam, &Result) == S_OK)
        return Result;

    return DefWindowProcW(Window, Message, WParam, LParam);
}

LRESULT
CALLBACK
TouchTooltip::KeyboardHookProc(
    _In_ int Code,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    TouchTooltip* Owner;

    TouchTooltipAcquireHookLock();
    Owner = TouchTooltipHookOwner;
    TouchTooltipReleaseHookLock();

    /* Bit 31 is the transition state; any key press hides the tooltip */
    if (Code >= 0 && Owner && !(LParam & 0x80000000))
        Owner->Hide();

    return CallNextHookEx(NULL, Code, WParam, LParam);
}

LRESULT
CALLBACK
TouchTooltip::MouseHookProc(
    _In_ int Code,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    TouchTooltip* Owner;

    TouchTooltipAcquireHookLock();
    Owner = TouchTooltipHookOwner;
    TouchTooltipReleaseHookLock();

    if (Code == HC_ACTION && Owner)
    {
        switch (WParam)
        {
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_XBUTTONDOWN:
            case WM_NCLBUTTONDOWN:
            case WM_NCRBUTTONDOWN:
            case WM_NCMBUTTONDOWN:
            case WM_NCXBUTTONDOWN:
                Owner->Hide();
                break;
        }
    }

    return CallNextHookEx(NULL, Code, WParam, LParam);
}

HRESULT
TouchTooltip::OnMessage(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    *Result = 0;

    switch (Message)
    {
        case WM_TIMER:
        {
            if (WParam == TOUCHTOOLTIP_TIMER_SHOW)
            {
                KillTimer(m_Window, TOUCHTOOLTIP_TIMER_SHOW);
                if (m_Sink)
                    m_Sink->OnShowTimer(m_Input, m_Type, m_Reshow);
                return S_OK;
            }

            if (WParam == TOUCHTOOLTIP_TIMER_HIDE)
            {
                KillTimer(m_Window, TOUCHTOOLTIP_TIMER_HIDE);
                Hide();
                return S_OK;
            }

            if (WParam == TOUCHTOOLTIP_TIMER_RESHOW)
            {
                KillTimer(m_Window, TOUCHTOOLTIP_TIMER_RESHOW);
                m_Reshow = FALSE;
                return S_OK;
            }

            return S_FALSE;
        }

        case WM_GETOBJECT:
        {
            HRESULT hr;

            if ((LONG)LParam != UiaRootObjectId)
                return S_FALSE;

            if (!m_Proxy)
            {
                m_Proxy = new (std::nothrow) TouchTooltipProxy(m_Window);
                if (!m_Proxy)
                    return E_OUTOFMEMORY;
            }

            hr = Schema::Init();
            if (FAILED(hr))
                return hr;

            /* The UIA entry points are not resolved yet; let DefWindowProc answer then */
            if (!Schema::UiaReturnRawElementProvider)
                return S_FALSE;

            *Result = Schema::UiaReturnRawElementProvider(m_Window, WParam, LParam, m_Proxy);
            return S_OK;
        }

        case WM_CLOSE:
            return S_OK;

        case WM_MOUSEACTIVATE:
            *Result = MA_NOACTIVATEANDEAT;
            return S_OK;

        case WM_USER:
        {
            BOOL Lost;

            /* Another tooltip took the hooks over */
            TouchTooltipAcquireHookLock();
            Lost = (TouchTooltipHookOwner != this);
            TouchTooltipReleaseHookLock();

            if (Lost)
                Hide();
            return S_OK;
        }

        case WM_ERASEBKGND:
            *Result = 1;
            return S_OK;

        case WM_PAINT:
        {
            PAINTSTRUCT PaintInfo;
            HDC Dc = BeginPaint(m_Window, &PaintInfo);

            if (Dc)
            {
                Paint(Dc);
                EndPaint(m_Window, &PaintInfo);
            }
            return S_OK;
        }
    }

    return S_FALSE;
}

HRESULT
TouchTooltip::ShowWorker(
    _In_ TOUCHTOOLTIP_INPUT Input,
    _In_ const RECT* Target,
    _In_ TOUCHTOOLTIP_PLACEMENT Placement)
{
    SIZE Size;
    int Delay;

    if (!m_Window)
        return E_UNEXPECTED;

    /* Hooks follow the input of the previous show or timer, as on Windows */
    EnsureHooksEnabled();
    KillTimer(m_Window, TOUCHTOOLTIP_TIMER_SHOW);
    KillTimer(m_Window, TOUCHTOOLTIP_TIMER_HIDE);

    m_Input = Input;
    m_Target = *Target;
    m_ScreenTarget = *Target;
    MapWindowPoints(m_Owner, NULL, (LPPOINT)&m_ScreenTarget, 2);
    m_Placement = Placement;

    Size = GetDesiredSize();
    DoPositioning(&Size, Input, Target, Placement);
    InvalidateRect(m_Window, NULL, TRUE);

    if (m_Visible)
        return S_OK;

    ShowWindow(m_Window, SW_SHOWNA);
    m_Visible = TRUE;

    Delay = TouchTooltipGetDelay(&TouchTooltipHideSource, TouchTooltipHideFactors, m_Type, m_Input);
    if (Delay >= 0)
        SetTimer(m_Window, TOUCHTOOLTIP_TIMER_HIDE, Delay, NULL);

    return S_OK;
}

VOID
TouchTooltip::DoPositioning(
    _In_ const SIZE* Size,
    _In_ TOUCHTOOLTIP_INPUT Input,
    _In_ const RECT* Target,
    _In_ TOUCHTOOLTIP_PLACEMENT Placement)
{
    RECT ScreenTarget = *Target;
    RECT Constraint;
    RECT Position;
    int Side;

    MapWindowPoints(m_Owner, NULL, (LPPOINT)&ScreenTarget, 2);

    /* Show keeps a gap around the target that depends on the input */
    if (m_FromShow)
    {
        int Gap;

        if (Input == TOUCHTOOLTIP_INPUT_TOUCH)
            Gap = TOUCHTOOLTIP_TOUCH_GAP;
        else if (Input != TOUCHTOOLTIP_INPUT_PROGRAMMATIC)
            Gap = TOUCHTOOLTIP_INPUT_GAP;
        else
            Gap = m_ProgrammaticOffset;

        Gap = ScaleRelativePixels(Gap);
        InflateRect(&ScreenTarget, Gap, Gap);
    }

    switch (Placement)
    {
        case TOUCHTOOLTIP_PLACEMENT_BELOW:
            Side = TouchTooltipSideBelow;
            break;

        case TOUCHTOOLTIP_PLACEMENT_LEFT:
            Side = TouchTooltipSideLeft;
            break;

        case TOUCHTOOLTIP_PLACEMENT_RIGHT:
            Side = TouchTooltipSideRight;
            break;

        default:
            Side = TouchTooltipSideAbove;
            break;
    }

    Constraint = GetConstraint();
    Position = TouchTooltipFindPosition(&Constraint, Size, &ScreenTarget, Side);
    SetWindowPos(m_Window, NULL, Position.left, Position.top, TouchTooltipWidth(&Position),
                 TouchTooltipHeight(&Position), SWP_NOZORDER | SWP_NOACTIVATE);
}

/* The content size changed; a shown tooltip moves to fit it */
VOID
TouchTooltip::ContentChanged()
{
    SIZE Size;

    if (!m_Visible)
        return;

    Size = GetDesiredSize();
    DoPositioning(&Size, m_Input, &m_Target, m_Placement);
    InvalidateRect(m_Window, NULL, TRUE);
}

/* Screen area the tooltip stays inside */
RECT
TouchTooltip::GetConstraint()
{
    MONITORINFO MonitorInfo;
    RECT Result;

    ZeroMemory(&MonitorInfo, sizeof(MonitorInfo));
    MonitorInfo.cbSize = sizeof(MonitorInfo);
    SetRectEmpty(&Result);

    if (m_CreateFlags & (TOUCHTOOLTIP_CREATE_CONSTRAIN_WORKAREA | TOUCHTOOLTIP_CREATE_CONSTRAIN_MONITOR))
    {
        GetMonitorInfoW(MonitorFromRect(&m_ScreenTarget, MONITOR_DEFAULTTONEAREST), &MonitorInfo);
        if (m_CreateFlags & TOUCHTOOLTIP_CREATE_CONSTRAIN_WORKAREA)
            Result = MonitorInfo.rcWork;
        else
            Result = MonitorInfo.rcMonitor;
    }
    else
    {
        RECT RootRect;
        RECT RootOwnerRect;
        RECT Windows;

        /* The owner's top level window and its root owner, clipped to their monitor */
        SetRectEmpty(&RootRect);
        SetRectEmpty(&RootOwnerRect);
        SetRectEmpty(&Windows);
        GetWindowRect(GetAncestor(m_RootWindow, GA_ROOT), &RootRect);
        GetWindowRect(GetAncestor(m_RootWindow, GA_ROOTOWNER), &RootOwnerRect);
        UnionRect(&Windows, &RootRect, &RootOwnerRect);

        GetMonitorInfoW(MonitorFromRect(&Windows, MONITOR_DEFAULTTOPRIMARY), &MonitorInfo);
        IntersectRect(&Result, &Windows, &MonitorInfo.rcMonitor);
    }

    return Result;
}

VOID
TouchTooltip::UpdateScaleFactor()
{
    if (m_Options & TOUCHTOOLTIP_OPTION_PER_MONITOR_SCALING)
        m_ScaleFactor = MulDiv(RosuiGetSystemDPI(), 100, 96);
}

int
TouchTooltip::ScaleRelativePixels(
    _In_ int Value)
{
    if (m_Options & TOUCHTOOLTIP_OPTION_PER_MONITOR_SCALING)
        return (int)((float)(m_ScaleFactor * Value) / 100.0f);

    return MulDiv(Value, RosuiGetSystemDPI(), 96);
}

VOID
TouchTooltip::EnsureHooksEnabled()
{
    TouchTooltipAcquireHookLock();

    if (TouchTooltipHookOwner != this)
    {
        if (TouchTooltipHookOwner)
        {
            PostMessageW(TouchTooltipHookWindow, WM_USER, 0, 0);
            TouchTooltipClearHooks();
        }

        /* Programmatic tooltips do not hide on input */
        if (m_Input != TOUCHTOOLTIP_INPUT_PROGRAMMATIC)
        {
            TouchTooltipKeyboardHook = SetWindowsHookExW(WH_KEYBOARD, &TouchTooltip::KeyboardHookProc,
                                                         (HINSTANCE)&__ImageBase, GetCurrentThreadId());
            TouchTooltipMouseHook = SetWindowsHookExW(WH_MOUSE, &TouchTooltip::MouseHookProc,
                                                      (HINSTANCE)&__ImageBase, GetCurrentThreadId());
        }

        TouchTooltipHookWindow = m_Window;
        TouchTooltipHookOwner = this;
    }

    TouchTooltipReleaseHookLock();
}

VOID
TouchTooltip::DisableHooks()
{
    TouchTooltipAcquireHookLock();
    if (TouchTooltipHookOwner == this)
        TouchTooltipClearHooks();
    TouchTooltipReleaseHookLock();
}

/* Text font, or the larger slider font */
HFONT
TouchTooltip::GetCurrentFont()
{
    BOOL Slider = !!(m_Options & TOUCHTOOLTIP_OPTION_SLIDER);
    HFONT* Font = Slider ? &m_SliderFont : &m_TextFont;

    if (!*Font)
    {
        LOGFONTW LogFont;

        ZeroMemory(&LogFont, sizeof(LogFont));
        LogFont.lfHeight = -MulDiv(Slider ? TOUCHTOOLTIP_SLIDER_POINTS : TOUCHTOOLTIP_TEXT_POINTS,
                                   RosuiGetSystemDPI(), 72);
        LogFont.lfWeight = Slider ? FW_SEMIBOLD : FW_NORMAL;
        LogFont.lfCharSet = DEFAULT_CHARSET;
        LogFont.lfQuality = CLEARTYPE_QUALITY;
        lstrcpynW(LogFont.lfFaceName, L"Segoe UI", ARRAYSIZE(LogFont.lfFaceName));
        *Font = CreateFontIndirectW(&LogFont);
    }

    return *Font;
}

UINT
TouchTooltip::GetTextFormat()
{
    UINT Format = DT_NOPREFIX | DT_EDITCONTROL;
    BOOL RightToLeft = (m_Direction == TOUCHTOOLTIP_LAYOUT_DIRECTION_RTL);

    if (m_Options & TOUCHTOOLTIP_OPTION_SINGLE_LINE)
        Format |= DT_SINGLELINE | DT_END_ELLIPSIS;
    else
        Format |= DT_WORDBREAK;

    if (m_Options & TOUCHTOOLTIP_OPTION_SLIDER)
        Format |= DT_CENTER;
    else if (RightToLeft)
        Format |= DT_RIGHT;

    if (RightToLeft)
        Format |= DT_RTLREADING;

    return Format;
}

/* Padding as left, top, right and bottom */
RECT
TouchTooltip::GetPadding(
    _In_ HFONT Font)
{
    RECT Padding;

    if (m_Options & TOUCHTOOLTIP_OPTION_SLIDER)
    {
        SetRect(&Padding, 0, ScaleRelativePixels(TOUCHTOOLTIP_PAD_TOP), 0,
                ScaleRelativePixels(TOUCHTOOLTIP_PAD_BOTTOM));
    }
    else
    {
        LOGFONTW LogFont;
        int Side = ScaleRelativePixels(TOUCHTOOLTIP_PAD_SIDE);

        /* Side padding gives back a sixth of the font size */
        ZeroMemory(&LogFont, sizeof(LogFont));
        if (Font && GetObjectW(Font, sizeof(LogFont), &LogFont))
            Side -= abs(LogFont.lfHeight) / 6;

        SetRect(&Padding, Side, ScaleRelativePixels(TOUCHTOOLTIP_PAD_TOP), Side,
                ScaleRelativePixels(TOUCHTOOLTIP_PAD_BOTTOM));
    }

    return Padding;
}

/* Text extent for the current font and options, wrapped at MaxWidth */
SIZE
TouchTooltip::MeasureText(
    _In_ HDC Dc,
    _In_ int MaxWidth)
{
    LPCWSTR Text = m_Text ? m_Text : L"";
    LPCWSTR Break = NULL;
    UINT Format = GetTextFormat() | DT_CALCRECT;
    TEXTMETRICW Metrics;
    SIZE Extent;
    RECT Part;

    if (m_Options & TOUCHTOOLTIP_OPTION_SECONDARY_LAST_LINE)
    {
        Break = wcsrchr(Text, L'\n');
        if (Break && !Break[1])
            Break = NULL;
    }

    SetRect(&Part, 0, 0, MaxWidth, 0);
    DrawTextW(Dc, Text, Break ? (int)(Break - Text) : -1, &Part, Format);
    Extent.cx = TouchTooltipWidth(&Part);
    Extent.cy = TouchTooltipHeight(&Part);

    if (Break)
    {
        SetRect(&Part, 0, 0, MaxWidth, 0);
        DrawTextW(Dc, Break + 1, -1, &Part, Format);
        Extent.cx = std::max<LONG>(Extent.cx, TouchTooltipWidth(&Part));
        Extent.cy += TouchTooltipHeight(&Part);
    }

    if (m_MaxLines && GetTextMetricsW(Dc, &Metrics))
        Extent.cy = std::min<LONG>(Extent.cy, (LONG)(m_MaxLines * Metrics.tmHeight));

    Extent.cx = std::min<LONG>(Extent.cx, (LONG)MaxWidth);
    return Extent;
}

/* Window size for the content, limited like the container on Windows */
SIZE
TouchTooltip::GetDesiredSize()
{
    RECT Bounds = GetConstraint();
    SIZE Size = { 0, 0 };
    HFONT Font;
    HFONT OldFont;
    RECT Padding;
    SIZE Text;
    int Border;
    int MaxWidth;
    int MaxHeight;
    HDC Dc;

    /* Rich DirectUI content is not rendered here */
    if (!m_HasText)
        return Size;

    InflateRect(&Bounds, -TOUCHTOOLTIP_EDGE_MARGIN, -TOUCHTOOLTIP_EDGE_MARGIN);
    MaxWidth = std::min<int>(m_MaxWidth, TouchTooltipWidth(&Bounds));
    MaxHeight = TouchTooltipHeight(&Bounds);

    Font = GetCurrentFont();
    Padding = GetPadding(Font);
    Border = ScaleRelativePixels(TOUCHTOOLTIP_BORDER);

    Dc = GetDC(m_Window);
    if (!Dc)
        return Size;

    OldFont = (HFONT)SelectObject(Dc, Font);
    Text = MeasureText(Dc, std::max<LONG>(MaxWidth - 2 * Border - Padding.left - Padding.right, 1));
    SelectObject(Dc, OldFont);
    ReleaseDC(m_Window, Dc);

    Size.cx = std::min<LONG>(Text.cx + 2 * Border + Padding.left + Padding.right, (LONG)MaxWidth);
    Size.cy = std::min<LONG>(Text.cy + 2 * Border + Padding.top + Padding.bottom, (LONG)MaxHeight);
    return Size;
}

VOID
TouchTooltip::Paint(
    _In_ HDC Dc)
{
    LPCWSTR Text = m_Text ? m_Text : L"";
    LPCWSTR Break = NULL;
    UINT Format = GetTextFormat();
    COLORREF TextColor = GetSysColor(COLOR_INFOTEXT);
    RECT Client;
    RECT Edge;
    RECT Area;
    RECT Padding;
    HFONT Font;
    HFONT OldFont;
    HBRUSH Brush;
    int Border;

    GetClientRect(m_Window, &Client);
    if (!m_HasText)
        return;

    Font = GetCurrentFont();
    Padding = GetPadding(Font);
    Border = ScaleRelativePixels(TOUCHTOOLTIP_BORDER);

    /* Immersive tooltip colors do not exist here, so the system tooltip colors stand in */
    FillRect(Dc, &Client, GetSysColorBrush(COLOR_INFOBK));

    Brush = GetSysColorBrush(COLOR_WINDOWFRAME);
    SetRect(&Edge, Client.left, Client.top, Client.right, Client.top + Border);
    FillRect(Dc, &Edge, Brush);
    SetRect(&Edge, Client.left, Client.bottom - Border, Client.right, Client.bottom);
    FillRect(Dc, &Edge, Brush);
    SetRect(&Edge, Client.left, Client.top, Client.left + Border, Client.bottom);
    FillRect(Dc, &Edge, Brush);
    SetRect(&Edge, Client.right - Border, Client.top, Client.right, Client.bottom);
    FillRect(Dc, &Edge, Brush);

    Area = Client;
    Area.left += Border + Padding.left;
    Area.top += Border + Padding.top;
    Area.right -= Border + Padding.right;
    Area.bottom -= Border + Padding.bottom;
    if (Area.right <= Area.left || Area.bottom <= Area.top)
        return;

    if (m_Options & TOUCHTOOLTIP_OPTION_SECONDARY_LAST_LINE)
    {
        Break = wcsrchr(Text, L'\n');
        if (Break && !Break[1])
            Break = NULL;
    }

    OldFont = (HFONT)SelectObject(Dc, Font);
    SetBkMode(Dc, TRANSPARENT);
    SetTextColor(Dc, TextColor);

    if (Break)
    {
        RECT Head = Area;
        int Length = (int)(Break - Text);

        DrawTextW(Dc, Text, Length, &Head, Format | DT_CALCRECT);
        Head.left = Area.left;
        Head.right = Area.right;
        Head.bottom = std::min<LONG>(Head.bottom, Area.bottom);
        DrawTextW(Dc, Text, Length, &Head, Format);

        Area.top = Head.bottom;
        SetTextColor(Dc, GetSysColor(COLOR_GRAYTEXT));
        if (Area.top < Area.bottom)
            DrawTextW(Dc, Break + 1, -1, &Area, Format);
    }
    else
    {
        DrawTextW(Dc, Text, -1, &Area, Format);
    }

    SelectObject(Dc, OldFont);
}

/* Destroys the current content, text or rich element */
VOID
TouchTooltip::DropContent()
{
    if (m_Text)
    {
        HeapFree(GetProcessHeap(), 0, m_Text);
        m_Text = NULL;
    }

    if (m_RichContent)
    {
        m_RichContent->Destroy(false);
        m_RichContent = NULL;
    }

    m_HasText = FALSE;
    m_MaxLines = 0;
}

} // namespace DirectUI

HRESULT
WINAPI
CreateTouchTooltip(
    _In_opt_ HWND Owner,
    _In_ TOUCHTOOLTIP_CREATE_FLAGS Flags,
    _In_ REFIID Riid,
    _Outptr_ void** Object)
{
    DirectUI::TouchTooltip* Tooltip;
    HRESULT hr;

    *Object = NULL;

    Tooltip = new (std::nothrow) DirectUI::TouchTooltip(Owner, Flags);
    if (!Tooltip)
        return E_OUTOFMEMORY;

    hr = Tooltip->InitializeWindow();
    if (SUCCEEDED(hr))
        hr = Tooltip->QueryInterface(Riid, Object);

    Tooltip->Release();
    return hr;
}

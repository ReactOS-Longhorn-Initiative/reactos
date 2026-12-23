/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Flat progress bar with a determinate fill and an indeterminate mode
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"

#include <strsafe.h>

namespace DirectUI
{

/* Fill color when Foreground does not name one; alpha is the top byte */
static const COLORREF s_DefaultIndicatorColor = 0xFFFF2E12;

/* Track color when Background does not name one: white at about a third opacity */
static const COLORREF s_DefaultTrackColor = 0x59FFFFFF;

/* Width given to a bar whose markup leaves the width open */
static const int s_DefaultBarWidth = 280;

/* Bar thickness in 96 DPI pixels when AutoHeight sizes it */
static const int s_DefaultBarHeight = 6;

IClassInfo* ModernProgressBar::s_pClassInfo;

static
Value*
WINAPI
RosuiProgressMaximumDefault()
{
    static Value* s_Maximum = Value::CreateInt(100);

    s_Maximum->AddRef();
    return s_Maximum;
}

const PropertyInfo*
WINAPI
ModernProgressBar::MaximumProp()
{
    static PropertyInfoData s_Data = {};
    static PropCapability s_Type = { ValueType::Int, 0, UINT_MAX };
    static PropertyInfo s_Info = { (const wchar_t*)L"Maximum", 2, 0x20000, &s_Type, NULL,
                                   RosuiProgressMaximumDefault, &s_Data };

    return &s_Info;
}

const PropertyInfo* ModernProgressBar::properties[10] =
{
    ModernProgressBar::PositionProp(),
    ModernProgressBar::MinimumProp(),
    ModernProgressBar::MaximumProp(),
    ModernProgressBar::StateProp(),
    ModernProgressBar::DeterminateProp(),
    ModernProgressBar::AutoHeightProp(),
    ModernProgressBar::ActivityOccuringProp(),
    ModernProgressBar::SmoothFillAnimationProp(),
    ModernProgressBar::IndependentAnimationsProp(),
    ModernProgressBar::AddLayeredRefProp()
};

static
int
RosuiReadIntProperty(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)())
{
    Value* Read = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int Result = 0;

    if (Read->GetType() == (int)ValueType::Int)
        Result = Read->GetInt();

    Read->Release();
    return Result;
}

static
bool
RosuiReadBoolProperty(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)())
{
    Value* Read = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool Result = false;

    if (Read->GetType() == (int)ValueType::Bool)
        Result = Read->GetBool();

    Read->Release();
    return Result;
}

/* The solid color of a color property, or Fallback when it holds anything else */
static
COLORREF
RosuiReadSolidColor(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ COLORREF Fallback)
{
    Value* Read = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    const Fill* ColorFill = Read->GetFill();
    COLORREF Result = Fallback;

    if (ColorFill && ColorFill->dType == ROSUI_FILL_SOLID && (ColorFill->ref.cr >> 24))
        Result = ColorFill->ref.cr;

    Read->Release();
    return Result;
}

/* Paints Box with a color whose top byte is the opacity */
static
void
RosuiFillTranslucent(
    _In_ HDC Dc,
    _In_ const RECT& Box,
    _In_ COLORREF Color)
{
    BYTE Opacity = (BYTE)(Color >> 24);
    BITMAPINFO Info = {};
    BLENDFUNCTION Blend = { AC_SRC_OVER, 0, Opacity, 0 };
    DWORD Pixel = RGB(GetBValue(Color), GetGValue(Color), GetRValue(Color));
    HBRUSH Brush;
    HDC SourceDc;
    HBITMAP Source;
    void* Bits = NULL;

    if (Box.right <= Box.left || Box.bottom <= Box.top || !Opacity)
        return;

    if (Opacity == 0xFF)
    {
        Brush = CreateSolidBrush(Color & 0x00FFFFFF);
        if (Brush)
        {
            FillRect(Dc, &Box, Brush);
            DeleteObject(Brush);
        }
        return;
    }

    /* A single DIB pixel stretched over the box carries the color into AlphaBlend */
    Info.bmiHeader.biSize = sizeof(Info.bmiHeader);
    Info.bmiHeader.biWidth = 1;
    Info.bmiHeader.biHeight = 1;
    Info.bmiHeader.biPlanes = 1;
    Info.bmiHeader.biBitCount = 32;
    Info.bmiHeader.biCompression = BI_RGB;

    SourceDc = CreateCompatibleDC(Dc);
    Source = CreateDIBSection(Dc, &Info, DIB_RGB_COLORS, &Bits, NULL, 0);

    if (SourceDc && Source && Bits)
    {
        HGDIOBJ Previous = SelectObject(SourceDc, Source);

        *(DWORD*)Bits = Pixel;
        AlphaBlend(Dc, Box.left, Box.top, Box.right - Box.left, Box.bottom - Box.top,
                   SourceDc, 0, 0, 1, 1, Blend);
        SelectObject(SourceDc, Previous);
    }

    if (Source)
        DeleteObject(Source);
    if (SourceDc)
        DeleteDC(SourceDc);
}

ModernProgressBar::ModernProgressBar()
    : m_Minimum(0),
      m_Maximum(100),
      m_Position(0),
      m_IsDeterminate(false),
      m_IsAutoHeight(true),
      m_TrackColor(s_DefaultTrackColor)
{
}

ModernProgressBar::~ModernProgressBar()
{
}

HRESULT
WINAPI
ModernProgressBar::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    ModernProgressBar* NewBar;
    HRESULT hr;

    *Result = NULL;

    NewBar = HNewAndZero<ModernProgressBar>();
    if (!NewBar)
        return E_OUTOFMEMORY;

    hr = NewBar->Initialize(0, Parent, DeferCookie);
    if (FAILED(hr))
    {
        NewBar->Destroy(false);
        return hr;
    }

    *Result = NewBar;
    return S_OK;
}

long
ModernProgressBar::Initialize(
    _In_ unsigned int Flags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    HRESULT hr = Element::Initialize(0, Parent, DeferCookie);

    if (FAILED(hr))
        return hr;

    m_IsAutoHeight = IsAutoHeight();
    m_Minimum = GetMinimum();
    m_Maximum = GetMaximum();
    m_Position = GetPosition();
    m_IsDeterminate = IsDeterminate();
    m_TrackColor = RosuiReadSolidColor(this, BackgroundProp, s_DefaultTrackColor);

    SetAccessible(true);
    SetAccRole(ROLE_SYSTEM_PROGRESSBAR);
    return S_OK;
}

IClassInfo*
ModernProgressBar::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo*
WINAPI
ModernProgressBar::GetClassInfoPtr()
{
    return s_pClassInfo;
}

void
WINAPI
ModernProgressBar::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
WINAPI
ModernProgressBar::Register()
{
    return RosuiClassInfo<ModernProgressBar, Element, StandardCreator<ModernProgressBar>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"ModernProgressBar",
        properties,
        _countof(properties),
        TRUE);
}

int
ModernProgressBar::GetPosition()
{
    return RosuiReadIntProperty(this, PositionProp);
}

HRESULT
ModernProgressBar::SetPosition(
    _In_ int Position)
{
    return SetValue(PositionProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateInt(Position));
}

int
ModernProgressBar::GetMinimum()
{
    return RosuiReadIntProperty(this, MinimumProp);
}

HRESULT
ModernProgressBar::SetMinimum(
    _In_ int Minimum)
{
    return SetValue(MinimumProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateInt(Minimum));
}

int
ModernProgressBar::GetMaximum()
{
    return RosuiReadIntProperty(this, MaximumProp);
}

HRESULT
ModernProgressBar::SetMaximum(
    _In_ int Maximum)
{
    return SetValue(MaximumProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateInt(Maximum));
}

int
ModernProgressBar::GetState()
{
    return RosuiReadIntProperty(this, StateProp);
}

HRESULT
ModernProgressBar::SetState(
    _In_ int State)
{
    return SetValue(StateProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateInt(State));
}

bool
ModernProgressBar::IsDeterminate()
{
    return RosuiReadBoolProperty(this, DeterminateProp);
}

HRESULT
ModernProgressBar::SetDeterminate(
    _In_ bool Determinate)
{
    return SetValue(DeterminateProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(Determinate));
}

bool
ModernProgressBar::IsAutoHeight()
{
    return RosuiReadBoolProperty(this, AutoHeightProp);
}

HRESULT
ModernProgressBar::SetAutoHeight(
    _In_ bool AutoHeight)
{
    return SetValue(AutoHeightProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(AutoHeight));
}

bool
ModernProgressBar::IsActivityOccuring()
{
    return RosuiReadBoolProperty(this, ActivityOccuringProp);
}

HRESULT
ModernProgressBar::SetActivityOccuring(
    _In_ bool ActivityOccuring)
{
    return SetValue(ActivityOccuringProp, ROSUI_PROPERTY_VALUE_LOCAL,
                    Value::CreateBool(ActivityOccuring));
}

bool
ModernProgressBar::IsSmoothFillAnimation()
{
    return RosuiReadBoolProperty(this, SmoothFillAnimationProp);
}

HRESULT
ModernProgressBar::SetSmoothFillAnimation(
    _In_ bool SmoothFill)
{
    return SetValue(SmoothFillAnimationProp, ROSUI_PROPERTY_VALUE_LOCAL,
                    Value::CreateBool(SmoothFill));
}

bool
ModernProgressBar::IsIndependentAnimations()
{
    return RosuiReadBoolProperty(this, IndependentAnimationsProp);
}

HRESULT
ModernProgressBar::SetIndependentAnimations(
    _In_ bool Independent)
{
    return SetValue(IndependentAnimationsProp, ROSUI_PROPERTY_VALUE_LOCAL,
                    Value::CreateBool(Independent));
}

bool
ModernProgressBar::IsAddLayeredRef()
{
    return RosuiReadBoolProperty(this, AddLayeredRefProp);
}

HRESULT
ModernProgressBar::SetAddLayeredRef(
    _In_ bool AddLayeredRef)
{
    return SetValue(AddLayeredRefProp, ROSUI_PROPERTY_VALUE_LOCAL,
                    Value::CreateBool(AddLayeredRef));
}

void
ModernProgressBar::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    bool IsLocalStore = (Property && (Property->Flags & 3) == Index);

    if (IsLocalStore && NewValue)
    {
        if (Property == DeterminateProp())
        {
            m_IsDeterminate = NewValue->GetBool();
            _InitBarState();
        }
        else if (Property == PositionProp())
        {
            m_Position = NewValue->GetInt();
            _SetAccValue();
        }
        else if (Property == MinimumProp())
        {
            m_Minimum = NewValue->GetInt();
        }
        else if (Property == MaximumProp())
        {
            m_Maximum = NewValue->GetInt();
        }
        else if (Property == AutoHeightProp())
        {
            m_IsAutoHeight = NewValue->GetBool();
        }
        else if (Property == BackgroundProp())
        {
            COLORREF Track = RosuiReadSolidColor(this, BackgroundProp, 0);

            /* The bar paints the track itself, so the element background goes clear */
            if (Track >> 24)
            {
                m_TrackColor = Track;
                SetValue(BackgroundProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateColor(0));
            }
        }
        else if (Property == StateProp() && m_IsDeterminate && NewValue->GetInt() == 1)
        {
            m_Position = 0;
        }

        if (m_Gadget)
            InvalidateGadget(m_Gadget);
    }

    Element::OnPropertyChanged(Property, Index, OldValue, NewValue);
}

void
ModernProgressBar::OnDestroy()
{
    Element::OnDestroy();
}

void
ModernProgressBar::OnHosted(
    _In_ Element* NewRoot)
{
    Element::OnHosted(NewRoot);
    _InitBarState();
}

void
ModernProgressBar::OnUnHosted(
    _In_ Element* OldRoot)
{
    Element::OnUnHosted(OldRoot);
}

/*
 * The track spans the content box; the determinate fill grows from the leading edge in
 * proportion to Position over the Minimum to Maximum span.
 */
void
ModernProgressBar::Paint(
    _In_ HDC Dc,
    _In_ RECT const* Bounds,
    _In_opt_ RECT const* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
    RECT Padding = {};
    RECT Content;
    RECT Indicator;
    COLORREF IndicatorColor;
    int Span;
    int FillWidth;

    if (SkipBorder)
        SetRectEmpty(SkipBorder);
    if (SkipContent)
        SetRectEmpty(SkipContent);

    GetRenderPadding(&Padding);
    Content.left = Bounds->left + Padding.left;
    Content.top = Bounds->top + Padding.top;
    Content.right = Bounds->right - Padding.right;
    Content.bottom = Bounds->bottom - Padding.bottom;
    if (Content.right <= Content.left || Content.bottom <= Content.top)
        return;

    IndicatorColor = RosuiReadSolidColor(this, ForegroundProp, s_DefaultIndicatorColor);

    /* TODO: the indeterminate dot animation; the track alone shows activity for now */
    RosuiFillTranslucent(Dc, Content, m_TrackColor);
    if (!m_IsDeterminate || m_Position == 0)
        return;

    Span = m_Maximum - m_Minimum;
    FillWidth = Content.right - Content.left;
    if (Span > 0)
        FillWidth = MulDiv(FillWidth, m_Position, Span);

    if (FillWidth > Content.right - Content.left)
        FillWidth = Content.right - Content.left;
    if (FillWidth <= 0)
        return;

    Indicator = Content;
    if (IsRTL())
        Indicator.left = Content.right - FillWidth;
    else
        Indicator.right = Content.left + FillWidth;

    RosuiFillTranslucent(Dc, Indicator, IndicatorColor);
}

/* Sizes the bar once it is in a tree and gives it its accessible value */
void
ModernProgressBar::_InitBarState()
{
    if (!IsHosted())
    {
        _SetAccValue();
        return;
    }

    _SetHeight();
    if (GetWidth() < 0)
        SetWidth(s_DefaultBarWidth);

    if (!m_IsDeterminate)
        m_Position = 0;

    _SetAccValue();
}

void
ModernProgressBar::_SetHeight()
{
    RECT Padding = {};
    HDC ScreenDc;
    int Height;

    if (!m_IsAutoHeight && GetHeight() >= 0)
        return;

    ScreenDc = GetDC(NULL);
    Height = MulDiv(s_DefaultBarHeight, ScreenDc ? GetDeviceCaps(ScreenDc, LOGPIXELSY) : 96, 96);
    if (ScreenDc)
        ReleaseDC(NULL, ScreenDc);

    GetRenderPadding(&Padding);
    SetHeight(Height + Padding.top + Padding.bottom);
}

/* Determinate bars report their progress as a percentage */
void
ModernProgressBar::_SetAccValue()
{
    WCHAR Text[16];
    int Percent = 0;

    if (!m_IsDeterminate)
    {
        SetAccValue(NULL);
        return;
    }

    if (m_Maximum > m_Minimum)
        Percent = MulDiv(m_Position - m_Minimum, 100, m_Maximum - m_Minimum);

    StringCchPrintfW(Text, _countof(Text), L"%d%%", Percent);
    SetAccValue((const wchar_t*)Text);
}

} // namespace DirectUI

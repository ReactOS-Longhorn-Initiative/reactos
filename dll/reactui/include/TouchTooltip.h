/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Touch tooltip window interface
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

typedef enum TOUCHTOOLTIP_CREATE_FLAGS
{
    TOUCHTOOLTIP_CREATE_DEFAULT = 0x0,
    /* Leaves 0x10000 out of the DUI thread mode */
    TOUCHTOOLTIP_CREATE_PLAIN_THREAD = 0x1,
    /* Keeps the tooltip inside the work area of the target's monitor */
    TOUCHTOOLTIP_CREATE_CONSTRAIN_WORKAREA = 0x2,
    /* Keeps the tooltip inside the target's monitor */
    TOUCHTOOLTIP_CREATE_CONSTRAIN_MONITOR = 0x4
} TOUCHTOOLTIP_CREATE_FLAGS;

typedef enum TOUCHTOOLTIP_INPUT
{
    TOUCHTOOLTIP_INPUT_PROGRAMMATIC = 0,
    TOUCHTOOLTIP_INPUT_KEYBOARD = 1,
    TOUCHTOOLTIP_INPUT_MOUSE = 2,
    TOUCHTOOLTIP_INPUT_TOUCH = 3
} TOUCHTOOLTIP_INPUT;

typedef enum TOUCHTOOLTIP_TYPE
{
    TOUCHTOOLTIP_TYPE_TEXT = 0,
    TOUCHTOOLTIP_TYPE_RICH = 1
} TOUCHTOOLTIP_TYPE;

typedef enum TOUCHTOOLTIP_PLACEMENT
{
    TOUCHTOOLTIP_PLACEMENT_ABOVE = 0,
    TOUCHTOOLTIP_PLACEMENT_BELOW = 1,
    TOUCHTOOLTIP_PLACEMENT_LEFT = 2,
    TOUCHTOOLTIP_PLACEMENT_RIGHT = 3
} TOUCHTOOLTIP_PLACEMENT;

typedef enum TOUCHTOOLTIP_OPTION_FLAGS
{
    TOUCHTOOLTIP_OPTION_NONE = 0x0,
    /* Draws the text after the last line break in the secondary color */
    TOUCHTOOLTIP_OPTION_SECONDARY_LAST_LINE = 0x1,
    /* Larger centered text for slider values */
    TOUCHTOOLTIP_OPTION_SLIDER = 0x2,
    TOUCHTOOLTIP_OPTION_SINGLE_LINE = 0x4,
    TOUCHTOOLTIP_OPTION_NO_ACCESSIBILITY = 0x8,
    TOUCHTOOLTIP_OPTION_PER_MONITOR_SCALING = 0x10
} TOUCHTOOLTIP_OPTION_FLAGS;

typedef enum TOUCHTOOLTIP_LAYOUT_DIRECTION
{
    TOUCHTOOLTIP_LAYOUT_DIRECTION_DEFAULT = 0,
    TOUCHTOOLTIP_LAYOUT_DIRECTION_LTR = 1,
    TOUCHTOOLTIP_LAYOUT_DIRECTION_RTL = 2
} TOUCHTOOLTIP_LAYOUT_DIRECTION;

/* {13450b2e-1819-49a5-b997-800d02cc0980} */
DEFINE_GUID(IID_ITouchTooltip, 0x13450b2e, 0x1819, 0x49a5, 0xb9, 0x97, 0x80, 0x0d, 0x02, 0xcc, 0x09, 0x80);

struct ITouchTooltipEventSink : public IUnknown
{
    /* The show delay ran out; the owner shows the tooltip from here */
    virtual HRESULT STDMETHODCALLTYPE OnShowTimer(
        _In_ TOUCHTOOLTIP_INPUT Input,
        _In_ TOUCHTOOLTIP_TYPE Type,
        _In_ BOOL IsReshow) = 0;

    virtual HRESULT STDMETHODCALLTYPE OnHide() = 0;
};

struct ITouchTooltip : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE SetText(
        _In_opt_ LPCWSTR Text) = 0;

    /* A MaxLines of 0 means no limit */
    virtual HRESULT STDMETHODCALLTYPE SetTextWithMaxLines(
        _In_opt_ LPCWSTR Text,
        _In_ UINT MaxLines) = 0;

    virtual HRESULT STDMETHODCALLTYPE SetRichTooltip(
        _In_opt_ DirectUI::Element* Content) = 0;

    virtual HRESULT STDMETHODCALLTYPE GetOptions(
        _Out_ TOUCHTOOLTIP_OPTION_FLAGS* Options) = 0;

    virtual HRESULT STDMETHODCALLTYPE SetOptions(
        _In_ TOUCHTOOLTIP_OPTION_FLAGS Options) = 0;

    virtual HRESULT STDMETHODCALLTYPE SetDirection(
        _In_ TOUCHTOOLTIP_LAYOUT_DIRECTION Direction) = 0;

    virtual HRESULT STDMETHODCALLTYPE SetProgrammaticOffset(
        _In_ int Offset) = 0;

    virtual HRESULT STDMETHODCALLTYPE StartShowTimer(
        _In_ TOUCHTOOLTIP_INPUT Input,
        _In_ TOUCHTOOLTIP_TYPE Type) = 0;

    /* Target is in the owner's client coordinates */
    virtual HRESULT STDMETHODCALLTYPE Show(
        _In_ TOUCHTOOLTIP_INPUT Input,
        _In_ const RECT* Target,
        _In_ TOUCHTOOLTIP_PLACEMENT Placement) = 0;

    virtual HRESULT STDMETHODCALLTYPE ShowNearTouchPoint(
        _In_ const POINT* Point,
        _In_ TOUCHTOOLTIP_PLACEMENT Placement) = 0;

    virtual HRESULT STDMETHODCALLTYPE ShowNearMousePoint(
        _In_ const POINT* Point,
        _In_ TOUCHTOOLTIP_PLACEMENT Placement) = 0;

    virtual HRESULT STDMETHODCALLTYPE Hide() = 0;

    /* S_OK while shown, S_FALSE otherwise */
    virtual HRESULT STDMETHODCALLTYPE IsVisible() = 0;

    virtual HRESULT STDMETHODCALLTYPE Advise(
        _In_opt_ ITouchTooltipEventSink* Sink) = 0;

    virtual HRESULT STDMETHODCALLTYPE Unadvise() = 0;
};

EXTERN_C UILIB_API
HRESULT
WINAPI
CreateTouchTooltip(
    _In_opt_ HWND Owner,
    _In_ TOUCHTOOLTIP_CREATE_FLAGS Flags,
    _In_ REFIID Riid,
    _Outptr_ void** Object);

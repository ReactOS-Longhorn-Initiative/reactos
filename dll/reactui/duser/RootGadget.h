/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Root gadget bound to a host window
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "Child.h"

enum RootGadgetFlags
{
    RootFlagNone = 0,
    RootFlagUseGdiPlus = 4
};

class RootGadget : public Child
{
public:
    RootGadget();
    void PaintAll(_In_ HWND Hwnd);
    void PaintAllToDC(_In_ HWND Hwnd, _In_ HDC Hdc);
    void PaintTree(_In_ HWND Hwnd, _Inout_ PAINTSTRUCT& PaintStruct, _In_ bool ClearFirst = true);
    void SetLocation(_In_ RECT Area);
    void SendPaintEvent(_In_ Child* Target, _In_ HWND Hwnd, _In_ PAINTSTRUCT PaintStruct,
                        _In_ RECT WindowRegion);
    void HandleMouse(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam);
    void HandleMouseLeave();
    void HandleKeyboard(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam);
    static Child* SearchCord(_In_ Child* Root, _In_ int X, _In_ int Y);
    static Child* FindInputTarget(_In_ Child* Root, _In_ int X, _In_ int Y, _In_ UINT Style);
    void ChangeFocus(_In_ Child* NewFocus);
    void SetChildState(_In_ Child* Target, _In_ Child* NewFocus, _In_opt_ Child* OldFocus,
                       _In_ int FocusType);
    void InvalidateAnimating(_In_ HWND Hwnd);

    /* Most recently focused gadget in the process, each root keeps its own in m_Focus */
    static Child* focused;

    /* DirectComposition presentation for hosts with WS_EX_NOREDIRECTIONBITMAP */
    void InitDComp(_In_ HWND TopLevel);
    void RenderDComp(_In_ HWND GadgetHwnd);

    bool m_UseDComp = false;
    bool m_IsDCompDirty = true;

    /* Keyboard focus inside this root */
    Child* m_Focus = NULL;

    /* Last values passed to SetGadgetRootInfo, per mask bit */
    ROOT_INFO m_RootInfo = {};

    bool m_IsResizing = false;

    Child* m_MouseOver = NULL;
    Child* m_MouseCapture = NULL;

    /* Created by InitDComp and released when the root is deleted */
    struct ID3D11Device* m_D3DDevice = NULL;
    struct IDCompositionDevice* m_DCompDevice = NULL;
    struct IDCompositionTarget* m_DCompTarget = NULL;
    struct IDCompositionVisual* m_DCompVisual = NULL;
    struct IDCompositionSurface* m_DCompSurface = NULL;

private:
    void SetMouseOver(_In_opt_ Child* NewOver);
    void SendMouseFocusChange(_In_opt_ Child* Target, _In_opt_ Child* Gained,
                              _In_opt_ Child* Lost);
    void SendMouseEvent(_In_opt_ Child* Target, _In_ UINT Code, _In_ BYTE Button,
                        _In_ UINT MessageFlags, _In_ POINT Point, _In_ WPARAM KeyState);

    bool m_IsTrackingLeave = false;

    /* Where the press landed inside the captured gadget, drags are measured from it */
    POINT m_PressOffset = {};
    int m_DCompWidth = 0;
    int m_DCompHeight = 0;
};

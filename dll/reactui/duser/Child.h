/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Gadget tree node
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 *              Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#pragma once

#include <windows.h>
#include <list>
#include <map>
#include <vector>

#include "DUser.h"

/* Value written to PaintMsg::size */
#define ROSUI_PAINT_MSG_SIZE        64

class RootGadget;

/** @brief Forwards one message id (0 for all) from a gadget to a handler gadget. */
struct GadgetMessageHandler
{
    int Message;
    class Child* Handler;
};

class Child
{
public:
    struct CREATE_INFO* m_CreateInfo;
    HWND m_Hwnd;
    Child* m_Parent;
    RootGadget* m_RootGadget;

    std::list<Child*> m_Children;

    /* Position relative to the parent and requested size */
    int m_X;
    int m_Y;
    int m_Width;
    int m_Height;

    /* Position in host client coordinates and size clipped to the parent */
    int m_ActualX;
    int m_ActualY;
    int m_ActualWidth;
    int m_ActualHeight;

    bool m_IsManualPaint;

    /* Kept in the base class because the filter APIs cast every gadget to RootGadget */
    unsigned int m_EventFlags;
    unsigned int m_RootFlags;

    /* Repainted by the root's animation timer */
    bool m_IsAnimating;

    /* Hidden gadgets and their subtrees neither paint nor hit-test */
    bool m_IsVisible;

    /* Created by CreateGadget as a window host; m_RootGadget is only trustworthy for these */
    bool m_IsRoot;

    /* Set once DeleteHandle starts tearing the gadget down */
    bool m_IsDeleting;

    DWORD m_ThreadId;

    /* GS_* bits for GetGadgetStyle, painting follows m_IsVisible */
    /* TODO: true GS_VISIBLE semantics need dui70 to stop using SetGadgetVisible */
    UINT m_Style;
    UINT m_Flags;

    /* Zero until GetGadgetTicket hands one out */
    DWORD m_Ticket;

    /* Transform, stored for the getters; painting ignores it */
    float m_Rotation;
    float m_ScaleX;
    float m_ScaleY;
    float m_CenterX;
    float m_CenterY;

    /* Background fill painted under the gadget, either GDI or GDI+ */
    HBRUSH m_FillBrush;
    BYTE m_FillAlpha;
    int m_FillWidth;
    int m_FillHeight;
    Gdiplus::Brush* m_FillBrushF;

    BUFFER_INFO m_BufferInfo;
    LAYER_INFO m_LayerInfo;

    int m_LayeredRefCount;
    int m_ClipInsideRefCount;
    bool m_IsRestoreCachedLayeredRef;

    std::map<int, void*> m_Properties;

    /* Handlers this gadget forwards to, and gadgets that forward to this one */
    std::vector<GadgetMessageHandler> m_Handlers;
    std::vector<Child*> m_HandlerSources;

    Child();

    void SetRect(_In_ int X, _In_ int Y, _In_ int Width, _In_ int Height, _In_ int Flags);
    RECT ComputeRect();
    Child* GetActualRoot();

    void AddChild(_In_ Child* NewChild);
    void RecalculateRect();

    /* DUSER_SYNCADAPTOR to this gadget if it is an adaptor, or to every adaptor below it */
    void SendSyncAdaptor(_In_ UINT Code);
    void SyncAdaptors(_In_ UINT Code);

    /* The parser builds trees bottom-up, so the host window has to flow down later */
    void PropagateRootInfo(_In_opt_ HWND Hwnd, _In_opt_ RootGadget* Root);

    void Paint(_In_ HWND Hwnd, _In_ PAINTSTRUCT PaintStruct, _In_ int Depth);
};

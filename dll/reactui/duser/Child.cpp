/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Gadget tree node geometry and painting
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 *              Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include <algorithm>
#include "GadgetFill.h"

/* Message sent to self-painting gadgets instead of DUSER_PAINT */
#define ROSUI_MANUAL_PAINT_MSG      0x8400

Child::Child() :
    m_CreateInfo(NULL),
    m_Hwnd(NULL),
    m_Parent(NULL),
    m_RootGadget(NULL),
    m_X(0),
    m_Y(0),
    m_Width(0),
    m_Height(0),
    m_ActualX(0),
    m_ActualY(0),
    m_ActualWidth(0),
    m_ActualHeight(0),
    m_IsManualPaint(false),
    m_EventFlags(0),
    m_RootFlags(0),
    m_IsAnimating(false),
    m_IsVisible(true),
    m_IsRoot(false),
    m_IsDeleting(false),
    m_ThreadId(GetCurrentThreadId()),
    m_Style(GS_VISIBLE | GS_ENABLED),
    m_Flags(0),
    m_Ticket(0),
    m_Rotation(0.0f),
    m_ScaleX(1.0f),
    m_ScaleY(1.0f),
    m_CenterX(0.0f),
    m_CenterY(0.0f),
    m_FillBrush(NULL),
    m_FillAlpha(ROSUI_OPAQUE_ALPHA),
    m_FillWidth(0),
    m_FillHeight(0),
    m_FillBrushF(NULL),
    m_BufferInfo(),
    m_LayerInfo(),
    m_LayeredRefCount(0),
    m_ClipInsideRefCount(0),
    m_IsRestoreCachedLayeredRef(false)
{
    m_BufferInfo.Size = sizeof(m_BufferInfo);
    m_BufferInfo.Alpha = ROSUI_OPAQUE_ALPHA;
    m_LayerInfo.Size = sizeof(m_LayerInfo);
}

void
Child::SetRect(
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height,
    _In_ int Flags)
{
    RECT OldRect = { m_ActualX, m_ActualY, m_ActualX + m_ActualWidth, m_ActualY + m_ActualHeight };
    RECT NewRect;

    m_X = X;
    m_Y = Y;
    m_Width = Width;
    m_Height = Height;

    RecalculateRect();

    /* Repaint both the area left behind and the area moved into */
    NewRect = { m_ActualX, m_ActualY, m_ActualX + m_ActualWidth, m_ActualY + m_ActualHeight };
    if (!m_Hwnd || EqualRect(&OldRect, &NewRect))
        return;

    if (m_RootGadget)
        m_RootGadget->m_IsDCompDirty = true;

    InvalidateRect(m_Hwnd, &OldRect, FALSE);
    InvalidateRect(m_Hwnd, &NewRect, FALSE);
}

void
Child::SendSyncAdaptor(
    _In_ UINT Code)
{
    SyncAdaptorMsg Message = {};

    if (m_IsDeleting || !(m_Style & GS_ADAPTOR) || !m_CreateInfo || !m_CreateInfo->GadgetProc)
        return;

    Message.Size = sizeof(Message);
    Message.Message = DUSER_SYNCADAPTOR;
    Message.Gadget = (HGADGET)this;
    Message.Code = Code;
    m_CreateInfo->GadgetProc((HGADGET)this, m_CreateInfo->GadgetData, &Message);
}

void
Child::SyncAdaptors(
    _In_ UINT Code)
{
    /* A subtree being deleted has nothing left to sync */
    if (m_IsDeleting)
        return;

    SendSyncAdaptor(Code);

    for (Child* Item : m_Children)
        Item->SyncAdaptors(Code);
}

void
Child::RecalculateRect()
{
    RECT OldRect = { m_ActualX, m_ActualY, m_ActualX + m_ActualWidth, m_ActualY + m_ActualHeight };
    RECT NewRect;

    if (m_Parent)
    {
        m_ActualX = m_X + m_Parent->m_ActualX;
        m_ActualY = m_Y + m_Parent->m_ActualY;
        m_ActualWidth = (std::min)(m_Width, (std::max)(0, m_Parent->m_ActualWidth - m_X));
        m_ActualHeight = (std::min)(m_Height, (std::max)(0, m_Parent->m_ActualHeight - m_Y));
    }
    else
    {
        m_ActualX = m_X;
        m_ActualY = m_Y;
        m_ActualWidth = m_Width;
        m_ActualHeight = m_Height;
    }

    /* Adaptors move their windows with the gadget, so they hear about every real change */
    NewRect = { m_ActualX, m_ActualY, m_ActualX + m_ActualWidth, m_ActualY + m_ActualHeight };
    if (!EqualRect(&OldRect, &NewRect))
        SendSyncAdaptor(ROSUI_SYNC_RECT);

    for (Child* Item : m_Children)
        Item->RecalculateRect();
}

void
Child::AddChild(
    _In_ Child* NewChild)
{
    if (!m_RootGadget)
        m_RootGadget = (RootGadget*)this;

    /* The attached subtree may already have descendants that need the host window */
    NewChild->PropagateRootInfo(m_Hwnd, m_RootGadget);
    m_Children.push_back(NewChild);
}

void
Child::PropagateRootInfo(
    _In_opt_ HWND Hwnd,
    _In_opt_ RootGadget* Root)
{
    m_Hwnd = Hwnd;
    m_RootGadget = Root;

    for (Child* Item : m_Children)
        Item->PropagateRootInfo(Hwnd, Root);
}

void
Child::Paint(
    _In_ HWND Hwnd,
    _In_ PAINTSTRUCT PaintStruct,
    _In_ int Depth)
{
    if (!m_IsVisible)
        return;

    RosuiPaintGadgetFill(this, PaintStruct.hdc);

    if (!m_IsManualPaint)
    {
        m_RootGadget->SendPaintEvent(this, Hwnd, PaintStruct, PaintStruct.rcPaint);

        for (Child* Item : m_Children)
            Item->Paint(Hwnd, PaintStruct, Depth + 1);
        return;
    }

    RECT Area;
    Area.left = m_ActualX;
    Area.top = m_ActualY;
    Area.right = m_ActualX + m_ActualWidth;
    Area.bottom = m_ActualY + m_ActualHeight;

    PaintMsg Message = {};
    Message.Size = ROSUI_PAINT_MSG_SIZE;
    Message.Message = ROSUI_MANUAL_PAINT_MSG;
    Message.Gadget = (HGADGET)this;
    Message.UseGdiPlus = FALSE;
    Message.Dc = PaintStruct.hdc;
    Message.Area = &Area;
    /* TODO: does rcPaint need adjusting? */
    Message.AreaToDraw = &PaintStruct.rcPaint;

    m_CreateInfo->GadgetProc((HGADGET)this, m_CreateInfo->GadgetData, &Message);
}

RECT
Child::ComputeRect()
{
    RECT Result;

    RecalculateRect();

    Result.left = m_ActualX;
    Result.top = m_ActualY;
    Result.right = m_ActualX + m_ActualWidth;
    Result.bottom = m_ActualY + m_ActualHeight;
    return Result;
}

Child*
Child::GetActualRoot()
{
    /* FIXME: returns the parent, not the top of the tree */
    return m_Parent;
}

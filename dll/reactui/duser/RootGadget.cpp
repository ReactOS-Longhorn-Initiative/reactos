/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Root gadget painting, input routing and DirectComposition presentation
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <windowsx.h>
#include <initguid.h>
#include <d3d11.h>
#include "dcompapi.h"
#include <dxgi1_2.h>

#include "GadgetFill.h"

#define NDEBUG
#include "rosuidebug.h"

#define ROSUI_FOCUS_MSG_SIZE        0x30
#define ROSUI_FOCUS_FORCE           3

/* Input encoding expected by dui70 (GINPUT_*, GMOUSE_*, GKEY_*, GBUTTON_*) */
#define ROSUI_INPUT_MOUSE           0
#define ROSUI_INPUT_KEYBOARD        1

#define ROSUI_MOUSE_MOVE            0
#define ROSUI_MOUSE_DOWN            1
#define ROSUI_MOUSE_UP              2
#define ROSUI_MOUSE_DRAG            3

#define ROSUI_KEY_DOWN              0
#define ROSUI_KEY_UP                1
#define ROSUI_KEY_CHAR              2
#define ROSUI_KEY_SYSDOWN           3
#define ROSUI_KEY_SYSUP             4
#define ROSUI_KEY_SYSCHAR           5

#define ROSUI_BUTTON_NONE           0
#define ROSUI_BUTTON_LEFT           1
#define ROSUI_BUTTON_RIGHT          2

/* Modifier bits (GMODIFIER_*) */
#define ROSUI_MODIFIER_LCONTROL     0x0001
#define ROSUI_MODIFIER_LSHIFT       0x0004
#define ROSUI_MODIFIER_LALT         0x0010
#define ROSUI_MODIFIER_LBUTTON      0x0040
#define ROSUI_MODIFIER_RBUTTON      0x0080
#define ROSUI_MODIFIER_MBUTTON      0x0100

#define ROSUI_KEY_PRESSED           0x8000

Child* RootGadget::focused = NULL;

RootGadget::RootGadget()
{
    m_IsRoot = true;
}

static
BOOL
PaintBufferedRoot(
    _In_ RootGadget* Root,
    _In_ HWND Hwnd,
    _In_ const PAINTSTRUCT& PaintStruct)
{
    const RECT& Area = PaintStruct.rcPaint;
    int Width = Area.right - Area.left;
    int Height = Area.bottom - Area.top;
    HDC MemoryDc = CreateCompatibleDC(PaintStruct.hdc);
    if (!MemoryDc)
        return FALSE;

    BOOL Painted = FALSE;
    HBITMAP Bitmap = CreateCompatibleBitmap(PaintStruct.hdc, Width, Height);
    if (Bitmap)
    {
        HGDIOBJ OldBitmap = SelectObject(MemoryDc, Bitmap);
        if (OldBitmap)
        {
            /* Keep gadget coordinates relative to the client origin. */
            PAINTSTRUCT Buffer = PaintStruct;
            Buffer.hdc = MemoryDc;
            SetViewportOrgEx(MemoryDc, -Area.left, -Area.top, NULL);
            Root->PaintTree(Hwnd, Buffer);
            Painted = BitBlt(PaintStruct.hdc, Area.left, Area.top, Width, Height,
                             MemoryDc, Area.left, Area.top, SRCCOPY);
            SelectObject(MemoryDc, OldBitmap);
        }
        DeleteObject(Bitmap);
    }
    DeleteDC(MemoryDc);
    return Painted;
}

void
RootGadget::PaintAll(
    _In_ HWND Hwnd)
{
    PAINTSTRUCT PaintStruct;

    if (!BeginPaint(Hwnd, &PaintStruct))
        return;

    if (!IsRectEmpty(&PaintStruct.rcPaint))
    {
        if (!(m_Style & GS_BUFFERED) || !PaintBufferedRoot(this, Hwnd, PaintStruct))
            PaintTree(Hwnd, PaintStruct);
    }
    EndPaint(Hwnd, &PaintStruct);
}

void
RootGadget::PaintAllToDC(
    _In_ HWND Hwnd,
    _In_ HDC Hdc)
{
    /* WM_PRINTCLIENT: paint the whole client area over what the caller already drew */
    PAINTSTRUCT PaintStruct = {};
    PaintStruct.hdc = Hdc;
    GetClientRect(Hwnd, &PaintStruct.rcPaint);
    PaintTree(Hwnd, PaintStruct, false);
}

void
RootGadget::PaintTree(
    _In_ HWND Hwnd,
    _Inout_ PAINTSTRUCT& PaintStruct,
    _In_ bool ClearFirst)
{
    RECT ClientRect = {};

    GetClientRect(Hwnd, &ClientRect);
    m_X = ClientRect.left;
    m_Y = ClientRect.top;
    m_Width = ClientRect.right - ClientRect.left;
    m_Height = ClientRect.bottom - ClientRect.top;

    /* WM_ERASEBKGND is suppressed, so clear stale pixels left by moved content */
    if (ClearFirst)
    {
        COLORREF Fill = (m_BufferInfo.Mask & ROSUI_BIM_FILL) ? m_BufferInfo.Fill : RGB(255, 255, 255);
        COLORREF OldFill = SetDCBrushColor(PaintStruct.hdc, Fill);
        FillRect(PaintStruct.hdc, &PaintStruct.rcPaint, (HBRUSH)GetStockObject(DC_BRUSH));
        SetDCBrushColor(PaintStruct.hdc, OldFill);
    }

    RosuiPaintGadgetFill(this, PaintStruct.hdc);

    SendPaintEvent(this, Hwnd, PaintStruct, PaintStruct.rcPaint);

    for (Child* Item : m_Children)
        Item->Paint(Hwnd, PaintStruct, 0);
}

void
RootGadget::SetLocation(
    _In_ RECT Area)
{
    m_X = Area.left;
    m_Y = Area.top;
    m_Width = Area.right - Area.left;
    m_Height = Area.bottom - Area.top;
    RecalculateRect();

    m_IsDCompDirty = true;
    InvalidateRect(m_Hwnd, &Area, FALSE);
}

void
RootGadget::SendPaintEvent(
    _In_ Child* Target,
    _In_ HWND Hwnd,
    _In_ PAINTSTRUCT PaintStruct,
    _In_ RECT WindowRegion)
{
    PaintMsg Message;
    RECT Area;

    if (!(m_EventFlags & ROSUI_FILTER_PAINT))
        return;

    Area.left = Target->m_ActualX;
    Area.top = Target->m_ActualY;
    Area.right = Target->m_ActualX + Target->m_ActualWidth;
    Area.bottom = Target->m_ActualY + Target->m_ActualHeight;

    ZeroMemory(&Message, sizeof(Message));
    Message.Size = ROSUI_PAINT_MSG_SIZE;
    Message.Message = DUSER_PAINT;
    Message.Gadget = (HGADGET)Target;
    Message.UseGdiPlus = FALSE;
    Message.Dc = PaintStruct.hdc;
    Message.Area = &Area;
    /* TODO: does rcPaint need adjusting? */
    Message.AreaToDraw = &PaintStruct.rcPaint;

    Target->m_CreateInfo->GadgetProc((HGADGET)Target, Target->m_CreateInfo->GadgetData, &Message);
}

static
UINT
ModifiersFromKeyState(
    _In_ WPARAM KeyState)
{
    UINT Modifiers = 0;

    if (KeyState & MK_CONTROL)
        Modifiers |= ROSUI_MODIFIER_LCONTROL;
    if (KeyState & MK_SHIFT)
        Modifiers |= ROSUI_MODIFIER_LSHIFT;
    if (KeyState & MK_LBUTTON)
        Modifiers |= ROSUI_MODIFIER_LBUTTON;
    if (KeyState & MK_RBUTTON)
        Modifiers |= ROSUI_MODIFIER_RBUTTON;
    if (KeyState & MK_MBUTTON)
        Modifiers |= ROSUI_MODIFIER_MBUTTON;

    return Modifiers;
}

static
BOOL
HasGadgetProc(
    _In_opt_ Child* Gadget)
{
    return Gadget && Gadget->m_CreateInfo && Gadget->m_CreateInfo->GadgetProc;
}

void
RootGadget::SendMouseFocusChange(
    _In_opt_ Child* Target,
    _In_opt_ Child* Gained,
    _In_opt_ Child* Lost)
{
    if (!HasGadgetProc(Target))
        return;

    ChangeStateMsg Message = {};
    Message.Size = sizeof(Message);
    Message.Message = DUSER_CHANGESTATE;
    Message.Gadget = (HGADGET)Target;
    Message.Command = DUSER_STATE_MOUSEFOCUS;
    Message.GadgetSet = (HGADGET)Gained;
    Message.GadgetLost = (HGADGET)Lost;

    Target->m_CreateInfo->GadgetProc((HGADGET)Target, Target->m_CreateInfo->GadgetData, &Message);
}

void
RootGadget::SetMouseOver(
    _In_opt_ Child* NewOver)
{
    Child* OldOver = m_MouseOver;

    if (NewOver == OldOver)
        return;

    m_MouseOver = NewOver;

    if (OldOver)
        SendMouseFocusChange(OldOver, NewOver, OldOver);
    if (NewOver)
        SendMouseFocusChange(NewOver, NewOver, OldOver);
}

void
RootGadget::SendMouseEvent(
    _In_opt_ Child* Target,
    _In_ UINT Code,
    _In_ BYTE Button,
    _In_ UINT MessageFlags,
    _In_ POINT Point,
    _In_ WPARAM KeyState)
{
    if (!HasGadgetProc(Target))
        return;

    MouseDragMsg Message = {};
    Message.Size = sizeof(Message);
    Message.Message = DUSER_MOUSE;
    Message.Gadget = (HGADGET)Target;
    Message.Device = ROSUI_INPUT_MOUSE;
    Message.Code = Code;
    Message.Modifiers = ModifiersFromKeyState(KeyState);
    Message.Time = (int)GetMessageTime();
    Message.ClientPoint = Point;
    Message.Button = Button;
    Message.MessageFlags = MessageFlags;

    if (Code == ROSUI_MOUSE_DOWN)
    {
        m_PressOffset.x = Point.x - Target->m_ActualX;
        m_PressOffset.y = Point.y - Target->m_ActualY;
    }
    else if (Code == ROSUI_MOUSE_DRAG)
    {
        Message.Delta.cx = Point.x - Target->m_ActualX - m_PressOffset.x;
        Message.Delta.cy = Point.y - Target->m_ActualY - m_PressOffset.y;
    }

    Target->m_CreateInfo->GadgetProc((HGADGET)Target, Target->m_CreateInfo->GadgetData, &Message);
}

void
RootGadget::InitDComp(
    _In_ HWND TopLevel)
{
#ifndef ROSUI_HAVE_DCOMP
    /* Built without dcomp.dll, so a host without a redirection surface shows nothing */
    DPRINT1("DirectComposition is not available in this build\n");
#else
    IDXGIDevice* DxgiDevice = NULL;
    HRESULT hr;

    /* Must run while the host is still top-level; the target survives reparenting */
    hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL,
                           D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION,
                           &m_D3DDevice, NULL, NULL);
    if (FAILED(hr))
    {
        hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_WARP, NULL,
                               D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION,
                               &m_D3DDevice, NULL, NULL);
    }
    if (FAILED(hr) || !m_D3DDevice)
    {
        DPRINT1("D3D11CreateDevice failed 0x%08lx\n", hr);
        return;
    }

    hr = m_D3DDevice->QueryInterface(IID_IDXGIDevice, (void**)&DxgiDevice);
    if (SUCCEEDED(hr))
    {
        hr = DCompositionCreateDevice(DxgiDevice, IID_IDCompositionDevice,
                                      (void**)&m_DCompDevice);
        DxgiDevice->Release();
    }
    if (FAILED(hr) || !m_DCompDevice)
    {
        DPRINT1("DCompositionCreateDevice failed 0x%08lx\n", hr);
        return;
    }

    hr = m_DCompDevice->CreateTargetForHwnd(TopLevel, TRUE, &m_DCompTarget);
    if (FAILED(hr) || !m_DCompTarget)
    {
        DPRINT1("CreateTargetForHwnd failed 0x%08lx\n", hr);
        return;
    }

    hr = m_DCompDevice->CreateVisual(&m_DCompVisual);
    if (FAILED(hr) || !m_DCompVisual)
    {
        DPRINT1("CreateVisual failed 0x%08lx\n", hr);
        return;
    }
    m_DCompTarget->SetRoot(m_DCompVisual);

    m_UseDComp = true;
    m_IsDCompDirty = true;
    DPRINT("composition target attached\n");
#endif
}

void
RootGadget::RenderDComp(
    _In_ HWND GadgetHwnd)
{
    IDXGISurface1* DxgiSurface = NULL;
    POINT DrawOffset = { 0, 0 };
    RECT ClientRect = {};
    HDC Hdc = NULL;
    HRESULT hr;
    int Width;
    int Height;

    if (!m_UseDComp || !m_DCompDevice || !m_DCompVisual)
        return;

    GetClientRect(GadgetHwnd, &ClientRect);
    Width = ClientRect.right - ClientRect.left;
    Height = ClientRect.bottom - ClientRect.top;
    if (Width <= 0 || Height <= 0)
        return;

    if (!m_DCompSurface || Width != m_DCompWidth || Height != m_DCompHeight)
    {
        if (m_DCompSurface)
        {
            m_DCompSurface->Release();
            m_DCompSurface = NULL;
        }

        /* GDI writes zero alpha, so the surface alpha is ignored */
        hr = m_DCompDevice->CreateSurface(Width, Height, DXGI_FORMAT_B8G8R8A8_UNORM,
                                          DXGI_ALPHA_MODE_IGNORE, &m_DCompSurface);
        if (FAILED(hr) || !m_DCompSurface)
        {
            DPRINT1("CreateSurface %dx%d failed 0x%08lx\n", Width, Height, hr);
            m_DCompSurface = NULL;
            return;
        }

        m_DCompWidth = Width;
        m_DCompHeight = Height;
        m_DCompVisual->SetContent(m_DCompSurface);
    }

    hr = m_DCompSurface->BeginDraw(NULL, IID_IDXGISurface1, (void**)&DxgiSurface,
                                   &DrawOffset);
    if (FAILED(hr) || !DxgiSurface)
        return;

    hr = DxgiSurface->GetDC(FALSE, &Hdc);
    if (SUCCEEDED(hr) && Hdc)
    {
        PAINTSTRUCT PaintStruct = {};

        /* Paint in client coordinates, shifted to the surface's update region */
        SetViewportOrgEx(Hdc, DrawOffset.x, DrawOffset.y, NULL);

        PaintStruct.hdc = Hdc;
        PaintStruct.rcPaint = ClientRect;
        PaintTree(GadgetHwnd, PaintStruct);

        DxgiSurface->ReleaseDC(NULL);
    }

    m_DCompSurface->EndDraw();
    DxgiSurface->Release();

    m_DCompDevice->Commit();
    m_IsDCompDirty = false;
}

void
RootGadget::HandleMouse(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    POINT Point = { GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) };
    BYTE Button;

    /* The topmost gadget taking mouse focus gets the mouse, else the topmost gadget there */
    Child* Hit = FindInputTarget(this, Point.x, Point.y, GS_MOUSEFOCUS);
    if (!Hit)
        Hit = FindInputTarget(this, Point.x, Point.y, 0);

    /* While a button is held, input goes to the gadget that took the press */
    Child* Target = m_MouseCapture ? m_MouseCapture : Hit;

    switch (Message)
    {
        case WM_MOUSEMOVE:
        {
            if (!m_IsTrackingLeave)
            {
                TRACKMOUSEEVENT Track = { sizeof(Track), TME_LEAVE, m_Hwnd, 0 };

                if (TrackMouseEvent(&Track))
                    m_IsTrackingLeave = true;
            }

            if (m_MouseCapture)
            {
                /* Drag flags say whether the cursor is still over the captured gadget */
                SendMouseEvent(m_MouseCapture, ROSUI_MOUSE_DRAG, ROSUI_BUTTON_LEFT,
                               Hit == m_MouseCapture, Point, WParam);
            }
            else
            {
                SetMouseOver(Hit);
                SendMouseEvent(Target, ROSUI_MOUSE_MOVE, ROSUI_BUTTON_NONE, 0, Point, WParam);
            }
            break;
        }

        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDBLCLK:
        {
            if (Message == WM_LBUTTONDOWN || Message == WM_LBUTTONDBLCLK)
                Button = ROSUI_BUTTON_LEFT;
            else
                Button = ROSUI_BUTTON_RIGHT;

            m_MouseCapture = Hit;
            SetCapture(m_Hwnd);
            SendMouseEvent(Target, ROSUI_MOUSE_DOWN, Button, 0, Point, WParam);
            break;
        }

        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        {
            Button = (Message == WM_LBUTTONUP) ? ROSUI_BUTTON_LEFT : ROSUI_BUTTON_RIGHT;

            /* Releasing over the pressed gadget completes a click */
            SendMouseEvent(Target, ROSUI_MOUSE_UP, Button, Hit == Target, Point, WParam);
            m_MouseCapture = NULL;
            ReleaseCapture();
            SetMouseOver(Hit);
            break;
        }

        default:
            break;
    }
}

void
RootGadget::HandleMouseLeave()
{
    m_IsTrackingLeave = false;

    if (!m_MouseCapture)
        SetMouseOver(NULL);
}

void
RootGadget::HandleKeyboard(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    KeyboardMsg KeyMessage = {};
    UINT Modifiers = 0;
    Child* Target;
    UINT Code;

    switch (Message)
    {
        case WM_KEYDOWN:
            Code = ROSUI_KEY_DOWN;
            break;

        case WM_KEYUP:
            Code = ROSUI_KEY_UP;
            break;

        case WM_CHAR:
            Code = ROSUI_KEY_CHAR;
            break;

        case WM_SYSKEYDOWN:
            Code = ROSUI_KEY_SYSDOWN;
            break;

        case WM_SYSKEYUP:
            Code = ROSUI_KEY_SYSUP;
            break;

        case WM_SYSCHAR:
            Code = ROSUI_KEY_SYSCHAR;
            break;

        default:
            return;
    }

    /* Without explicit focus the tree root gets the key and handles navigation */
    Target = m_Focus;

    /* Focus taken while the subtree was still detached only reached the process slot */
    if (!Target && focused && focused->m_RootGadget == this)
        Target = focused;
    if (!Target && !m_Children.empty())
        Target = m_Children.front();
    if (!HasGadgetProc(Target))
        return;

    if (GetKeyState(VK_CONTROL) & ROSUI_KEY_PRESSED)
        Modifiers |= ROSUI_MODIFIER_LCONTROL;
    if (GetKeyState(VK_SHIFT) & ROSUI_KEY_PRESSED)
        Modifiers |= ROSUI_MODIFIER_LSHIFT;
    if (GetKeyState(VK_MENU) & ROSUI_KEY_PRESSED)
        Modifiers |= ROSUI_MODIFIER_LALT;

    /* DUSER_MOUSE carries every input device; receivers branch on device */
    KeyMessage.Size = sizeof(KeyMessage);
    KeyMessage.Message = DUSER_MOUSE;
    KeyMessage.Gadget = (HGADGET)Target;
    KeyMessage.Device = ROSUI_INPUT_KEYBOARD;
    KeyMessage.Code = Code;
    KeyMessage.Modifiers = Modifiers;
    KeyMessage.Time = (int)GetMessageTime();
    KeyMessage.Character = (WCHAR)WParam;
    KeyMessage.RepeatCount = LOWORD(LParam);
    KeyMessage.KeyFlags = HIWORD(LParam);

    Target->m_CreateInfo->GadgetProc((HGADGET)Target, Target->m_CreateInfo->GadgetData,
                                     &KeyMessage);
}

static
VOID
InvalidateAnimatingSubtree(
    _In_ Child* Node,
    _In_ HWND Hwnd)
{
    if (Node->m_IsAnimating)
    {
        RECT NodeRect = Node->ComputeRect();
        InvalidateRect(Hwnd, &NodeRect, FALSE);
    }

    for (Child* Item : Node->m_Children)
        InvalidateAnimatingSubtree(Item, Hwnd);
}

void
RootGadget::InvalidateAnimating(
    _In_ HWND Hwnd)
{
    for (Child* Item : m_Children)
        InvalidateAnimatingSubtree(Item, Hwnd);
}

Child*
RootGadget::SearchCord(
    _In_ Child* Root,
    _In_ int X,
    _In_ int Y)
{
    if (!Root->m_IsVisible)
        return NULL;

    /* Children win over their parent; the last child paints last, so it is tried first */
    for (auto Item = Root->m_Children.rbegin(); Item != Root->m_Children.rend(); ++Item)
    {
        Child* Hit = SearchCord(*Item, X, Y);
        if (Hit)
            return Hit;
    }

    if (X >= Root->m_ActualX && X <= Root->m_ActualX + Root->m_ActualWidth &&
        Y >= Root->m_ActualY && Y <= Root->m_ActualY + Root->m_ActualHeight)
    {
        return Root;
    }

    return NULL;
}

/**
 * @brief Hit test for input: hidden and disabled subtrees are skipped and only gadgets
 * having every bit of Style can be the result.
 */
Child*
RootGadget::FindInputTarget(
    _In_ Child* Root,
    _In_ int X,
    _In_ int Y,
    _In_ UINT Style)
{
    if (!Root->m_IsVisible || !(Root->m_Style & GS_ENABLED))
        return NULL;

    for (auto Item = Root->m_Children.rbegin(); Item != Root->m_Children.rend(); ++Item)
    {
        Child* Hit = FindInputTarget(*Item, X, Y, Style);
        if (Hit)
            return Hit;
    }

    /* Right and bottom edges are outside, so an empty gadget never takes input */
    if ((Root->m_Style & Style) == Style &&
        X >= Root->m_ActualX && X < Root->m_ActualX + Root->m_ActualWidth &&
        Y >= Root->m_ActualY && Y < Root->m_ActualY + Root->m_ActualHeight)
    {
        return Root;
    }

    return NULL;
}

void
RootGadget::SetChildState(
    _In_ Child* Target,
    _In_ Child* NewFocus,
    _In_opt_ Child* OldFocus,
    _In_ int FocusType)
{
    ChangeFocusMsg Message = {};

    Message.Size = ROSUI_FOCUS_MSG_SIZE;
    Message.Message = DUSER_SETFOCUS;
    Message.Gadget = (HGADGET)NewFocus;
    Message.NewFocus = (HGADGET)NewFocus;
    Message.OldFocus = (HGADGET)OldFocus;
    Message.ElementLostFocus = (Target == OldFocus);
    Message.FocusFlags = (BYTE)FocusType;

    /* FIXME: always delivered to the new focus, even for the lost-focus notification */
    NewFocus->m_CreateInfo->GadgetProc((HGADGET)NewFocus, NewFocus->m_CreateInfo->GadgetData,
                                       &Message);
}

void
RootGadget::ChangeFocus(
    _In_ Child* NewFocus)
{
    Child* OldFocus;

    /* Detached subtrees get a placeholder root (see Child::AddChild) with no focus slot */
    if (m_IsRoot)
    {
        OldFocus = m_Focus;

        /* Focus taken while the subtree was still detached only reached the process slot */
        if (!OldFocus && focused && focused->m_RootGadget == this)
            OldFocus = focused;

        m_Focus = NewFocus;
    }
    else
    {
        OldFocus = focused;
    }

    focused = NewFocus;
    SetChildState(NewFocus, NewFocus, OldFocus, ROSUI_FOCUS_FORCE);
    if (OldFocus)
        SetChildState(OldFocus, NewFocus, OldFocus, ROSUI_FOCUS_FORCE);

    /* Keys reach the gadget through the host window; adaptors focus their own window */
    if (m_IsRoot && m_Hwnd && !(NewFocus->m_Style & GS_ADAPTOR) && GetFocus() != m_Hwnd)
        SetFocus(m_Hwnd);
}

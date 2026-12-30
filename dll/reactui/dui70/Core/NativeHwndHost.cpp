/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Top level window that hosts a root element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 *              Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

/* INCLUDES ******************************************************************/

#include "precomp.h"

#include "DUser.h"

/* GLOBALS *******************************************************************/

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

/* Property groups raised on the root element once it is hosted */
#define ROSUI_HOSTED_GROUPS 0x10000

/* The low four bits of WM_SYSCOMMAND's wParam are used by the system */
#define ROSUI_SYSCOMMAND_MASK 0xFFF0

/* The host window could not be registered or created */
#define ROSUI_E_HOST_WINDOW ((HRESULT)0x800403E9)

typedef BOOLEAN (WINAPI* ROSUI_SHOW_WINDOW)(HWND Window, int ShowCommand);
typedef BOOLEAN (WINAPI* ROSUI_DESTROY_WINDOW)(HWND Window);

/* user32 handle, loaded by NativeHWNDHost::Initialize */
HMODULE hHandleUser;

/* Registered "DUIAsyncDestroy" message, see NativeHWNDHost::AsyncDestroyMsg */
UINT gDestroyWindowMessage;

/* FUNCTIONS *****************************************************************/

namespace DirectUI
{

static VOID
DestroyWindowThroughUser32(
    _In_ HWND Window)
{
    ROSUI_DESTROY_WINDOW DestroyWindowProc =
        (ROSUI_DESTROY_WINDOW)GetProcAddress(hHandleUser, "DestroyWindow");

    DestroyWindowProc(Window);
}

static VOID
ShowWindowThroughUser32(
    _In_ HWND Window,
    _In_ int ShowCommand)
{
    ROSUI_SHOW_WINDOW ShowWindowProc =
        (ROSUI_SHOW_WINDOW)GetProcAddress(hHandleUser, "ShowWindow");

    ShowWindowProc(Window, ShowCommand);
}

/* Fits the root element's DirectUIHWND child and gadget to the new client size */
static VOID
ResizeRootElement(
    _In_ Element* Root,
    _In_ int Width,
    _In_ int Height)
{
    unsigned long DeferCookie = 0;
    Root->StartDefer(&DeferCookie);
    Root->SetWidth(Width);
    Root->SetHeight(Height);
    Root->EndDefer(DeferCookie);

    HWNDElement* RootHwndElement = (HWNDElement*)Root;
    HWND RenderWindow = RootHwndElement->GetHWND();
    if (RenderWindow)
        SetWindowPos(RenderWindow, NULL, 0, 0, Width, Height, SWP_NOZORDER);

    if (RootHwndElement->m_Gadget)
    {
        SetGadgetRect(RootHwndElement->m_Gadget, 0, 0, Width, Height, 0);
        RootHwndElement->PerformLayout(Width, Height);
    }

    if (RenderWindow)
        InvalidateRect(RenderWindow, NULL, FALSE);
}

NativeHWNDHost::NativeHWNDHost(
    _In_ const NativeHWNDHost& Other)
{
}

NativeHWNDHost::NativeHWNDHost() :
    m_Window(NULL),
    m_RootElement(NULL),
    m_Options(0),
    m_FocusWindow(NULL)
{
}

NativeHWNDHost::~NativeHWNDHost()
{
}

NativeHWNDHost&
NativeHWNDHost::operator=(
    _In_ const NativeHWNDHost& Other)
{
    return *this;
}

/* TODO: Handle more messages as functionality gets added */
LRESULT
WINAPI
NativeHWNDHost::WndProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    NativeHWNDHost* Host = (NativeHWNDHost*)GetWindowLongPtrA(Window, GWLP_USERDATA);

    if (Message == AsyncDestroyMsg())
        DestroyWindowThroughUser32(Window);

    switch (Message)
    {
        case WM_SYSCOMMAND:
        {
            if ((WParam & ROSUI_SYSCOMMAND_MASK) == SC_KEYMENU)
            {
                SendMessageA(Window, WM_CHANGEUISTATE,
                             MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS | UISF_HIDEACCEL), 0);
            }
            break;
        }

        case WM_DESTROY:
        {
            if (!Host)
                break;

            if (!(Host->m_Options & ROSUI_NHHO_NO_QUIT_ON_DESTROY))
                PostQuitMessage(0);

            Host->m_Window = NULL;

            /* FIXME: OBJID_CLIENT is -4, which is the window procedure index */
            SetWindowLongA(Window, OBJID_CLIENT, 0);
            break;
        }

        case WM_ERASEBKGND:
            if (Host && Host->m_RootElement && !(Host->m_Options & ROSUI_NHHO_HOST_CONTROLS_SIZE))
                return TRUE;
            break;

        case WM_SIZE:
        {
            if (GetWindowLongA(Window, GWL_STYLE) & WS_MINIMIZE)
                break;

            if (!Host || !Host->m_RootElement)
                break;

            DisableAnimations();
            if (!(Host->m_Options & ROSUI_NHHO_HOST_CONTROLS_SIZE))
                ResizeRootElement(Host->m_RootElement, LOWORD(LParam), HIWORD(LParam));
            EnableAnimations();
            break;
        }

        case WM_ACTIVATE:
        {
            if (!Host)
                break;

            if (Host->m_RootElement)
                Host->m_RootElement->SetWindowActive(WParam != 0);

            if (!WParam)
            {
                Host->SaveFocus();
            }
            else if (Host->RestoreFocus())
            {
                return 0;
            }
            break;
        }

        case WM_SETFOCUS:
        {
            if (Host->m_RootElement)
                SetFocus(((HWNDElement*)Host->m_RootElement)->GetHWND());
            break;
        }
    }

    if (Message == gDestroyWindowMessage)
        DestroyWindowThroughUser32(Window);

    LRESULT Result = 0;
    if (Host && Host->OnMessage(Message, WParam, LParam, &Result) == S_OK && Result == 0)
        return Result;

    return DefWindowProcW(Window, Message, WParam, LParam);
}

HRESULT
WINAPI
NativeHWNDHost::Create(
    _In_opt_ const wchar_t* ClassName,
    _In_opt_ const wchar_t* Title,
    _In_opt_ HWND Parent,
    _In_opt_ HICON Icon,
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height,
    _In_ int ExStyle,
    _In_ int Style,
    _In_opt_ HINSTANCE Instance,
    _In_ UINT Options,
    _Outptr_result_maybenull_ NativeHWNDHost** Result)
{
    NativeHWNDHost* NewHost = new NativeHWNDHost;
    *Result = NULL;

    HRESULT hr = NewHost->Initialize(ClassName, Title, Parent, Icon, X, Y, Width, Height,
                                     ExStyle, Style, Instance, Options);
    if (FAILED(hr))
        return hr;

    *Result = NewHost;
    return S_OK;
}

HRESULT
WINAPI
NativeHWNDHost::Create(
    _In_opt_ const wchar_t* Title,
    _In_opt_ HWND Parent,
    _In_opt_ HICON Icon,
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height,
    _In_ int ExStyle,
    _In_ int Style,
    _In_ unsigned int Options,
    _Outptr_result_maybenull_ NativeHWNDHost** Result)
{
    return Create(NULL, Title, Parent, Icon, X, Y, Width, Height, ExStyle, Style, NULL, Options,
                  Result);
}

void
NativeHWNDHost::DestroyWindow()
{
    PostMessageW(m_Window, AsyncDestroyMsg(), 0, 0);
}

HWND
NativeHWNDHost::GetHWND()
{
    return m_Window;
}

void
NativeHWNDHost::Host(
    _In_ Element* Root)
{
    if (!m_Window)
        return;

    /* TODO: Needs Element cleanup */
    m_RootElement = Root;

    RECT ClientRect = { 0 };
    GetClientRect(m_Window, &ClientRect);

    /* Fill the client area, then lay out and paint the gadget tree */
    int ClientWidth = ClientRect.right - ClientRect.left;
    int ClientHeight = ClientRect.bottom - ClientRect.top;
    HWND RenderWindow = ((HWNDElement*)Root)->GetHWND();
    if (RenderWindow)
    {
        SetWindowPos(RenderWindow, NULL, 0, 0, ClientWidth, ClientHeight,
                     SWP_NOZORDER | SWP_SHOWWINDOW);
    }

    if (Root->m_Gadget)
    {
        SetGadgetRect(Root->m_Gadget, 0, 0, ClientWidth, ClientHeight, 0);
        Root->PerformLayout(ClientWidth, ClientHeight);
        InvalidateGadget(Root->m_Gadget);
    }

    /* TODO: Call more things */
    Root->OnGroupChanged(ROSUI_HOSTED_GROUPS, true);
    Root->SetWindowActive(true);
}

HRESULT
NativeHWNDHost::Initialize(
    _In_opt_ const wchar_t* ClassName,
    _In_opt_ const wchar_t* Title,
    _In_opt_ HWND Parent,
    _In_opt_ HICON Icon,
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height,
    _In_ int ExStyle,
    _In_ int Style,
    _In_opt_ HINSTANCE Instance,
    _In_ UINT Options)
{
    HINSTANCE ClassInstance = Instance;

    /* Subclasses get here without Create */
    if (!hHandleUser)
        hHandleUser = LoadLibraryW(L"user32.dll");

    if (!ClassName)
        ClassName = L"NativeHWNDHost";

    /* Fall back to this module's own instance handle */
    if (!ClassInstance)
        ClassInstance = (HINSTANCE)&__ImageBase;

    WNDCLASSEXW WindowClass;
    ZeroMemory(&WindowClass, sizeof(WindowClass));
    WindowClass.cbSize = sizeof(WindowClass);
    /* The class is registered by the first host that uses it */
    if (!GetClassInfoExW(ClassInstance, ClassName, &WindowClass))
    {
        ZeroMemory(&WindowClass, sizeof(WindowClass));
        WindowClass.cbSize = sizeof(WindowClass);
        WindowClass.style = CS_GLOBALCLASS;
        WindowClass.lpfnWndProc = DefWindowProcW;
        WindowClass.hInstance = ClassInstance;
        WindowClass.hIcon = Icon;
        WindowClass.hCursor = LoadCursorA(NULL, IDC_ARROW);
        WindowClass.lpszClassName = ClassName;
        WindowClass.hbrBackground = (HBRUSH)COLOR_WINDOWFRAME;
        WindowClass.lpszMenuName = NULL;
        WindowClass.hIconSm = Icon;
        if (!RegisterClassExW(&WindowClass))
            return ROSUI_E_HOST_WINDOW;
    }

    HWND Window = CreateWindowExW(ExStyle, ClassName, Title, Style | WS_CLIPCHILDREN, X, Y, Width,
                                  Height, Parent, NULL, Instance, NULL);
    if (!Window)
        return S_OK;

    m_Window = Window;
    m_Options = Options;
    SetWindowLongPtrW(Window, GWLP_WNDPROC, (LONG_PTR)&NativeHWNDHost::WndProc);
    SetWindowLongPtrW(Window, GWLP_USERDATA, (LONG_PTR)this);

    if (!Parent)
    {
        SendMessageW(Window, WM_CHANGEUISTATE,
                     MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS | UISF_HIDEACCEL), 0);
    }

    return S_OK;
}

HRESULT
NativeHWNDHost::Initialize(
    _In_opt_ const wchar_t* Title,
    _In_opt_ HWND Parent,
    _In_opt_ HICON Icon,
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height,
    _In_ int ExStyle,
    _In_ int Style,
    _In_ UINT Options)
{
    return Initialize(NULL, Title, Parent, Icon, X, Y, Width, Height, ExStyle, Style, NULL,
                      Options);
}

int
NativeHWNDHost::RestoreFocus()
{
    if (!m_FocusWindow)
        return FALSE;

    SetFocus(m_FocusWindow);
    return TRUE;
}

void
NativeHWNDHost::SaveFocus()
{
    m_FocusWindow = GetFocus();
}

void
NativeHWNDHost::HideWindow()
{
    ShowWindowThroughUser32(m_Window, SW_HIDE);
}

void
NativeHWNDHost::ShowWindow(
    _In_ int ShowCommand)
{
    ShowWindowThroughUser32(m_Window, ShowCommand);
}

/* Windows 8 and later */
void
NativeHWNDHost::SetDefaultFocusID(
    _In_opt_ const wchar_t* FocusId)
{
}

HRESULT
NativeHWNDHost::OnMessage(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return S_FALSE;
}

Element*
NativeHWNDHost::GetElement()
{
    return m_RootElement;
}

UINT
WINAPI
NativeHWNDHost::AsyncDestroyMsg()
{
    if (!gDestroyWindowMessage)
        gDestroyWindowMessage = RegisterWindowMessageW(L"DUIAsyncDestroy");

    return gDestroyWindowMessage;
}

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Chaining handler procedures in front of a window procedure
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

/* Window property holding the AttachedWindow of a subclassed window */
#define ROSUI_ATTACH_PROPERTY       L"RosuiAttachedWndProc"

namespace
{

struct AttachedHandler
{
    ATTACHWNDPROC Proc;
    void* Context;
};

/** @brief Per-window state; handlers run newest first, then the previous procedure. */
struct AttachedWindow
{
    WNDPROC PreviousProc;
    bool IsAnsi;
    std::vector<AttachedHandler> Handlers;

    /* Nested calls in progress, the state is only freed once this drops to 0 */
    int CallDepth;
};

} // namespace

static
LRESULT
CALLBACK
AttachedWndProc(
    _In_ HWND Hwnd,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam);

static
LRESULT
CallPreviousProc(
    _In_ AttachedWindow* Data,
    _In_ HWND Hwnd,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    if (Data->IsAnsi)
        return CallWindowProcA(Data->PreviousProc, Hwnd, Message, WParam, LParam);

    return CallWindowProcW(Data->PreviousProc, Hwnd, Message, WParam, LParam);
}

static
WNDPROC
GetCurrentProc(
    _In_ AttachedWindow* Data,
    _In_ HWND Hwnd)
{
    if (Data->IsAnsi)
        return (WNDPROC)GetWindowLongPtrA(Hwnd, GWLP_WNDPROC);

    return (WNDPROC)GetWindowLongPtrW(Hwnd, GWLP_WNDPROC);
}

/** @brief Unhooks a window without handlers, unless someone subclassed it after us. */
static
VOID
ReleaseIfUnused(
    _In_ AttachedWindow* Data,
    _In_ HWND Hwnd)
{
    if (!Data->Handlers.empty() || Data->CallDepth)
        return;

    /* Still chained behind a later subclass: stay as a pass-through */
    if (GetCurrentProc(Data, Hwnd) != AttachedWndProc)
        return;

    if (Data->IsAnsi)
        SetWindowLongPtrA(Hwnd, GWLP_WNDPROC, (LONG_PTR)Data->PreviousProc);
    else
        SetWindowLongPtrW(Hwnd, GWLP_WNDPROC, (LONG_PTR)Data->PreviousProc);

    RemovePropW(Hwnd, ROSUI_ATTACH_PROPERTY);
    delete Data;
}

static
bool
IsHandlerAttached(
    _In_ AttachedWindow* Data,
    _In_ const AttachedHandler& Handler)
{
    for (const AttachedHandler& Entry : Data->Handlers)
    {
        if (Entry.Proc == Handler.Proc && Entry.Context == Handler.Context)
            return true;
    }

    return false;
}

static
LRESULT
CALLBACK
AttachedWndProc(
    _In_ HWND Hwnd,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    AttachedWindow* Data = (AttachedWindow*)GetPropW(Hwnd, ROSUI_ATTACH_PROPERTY);
    std::vector<AttachedHandler> Handlers;
    bool IsDestroying = (Message == WM_NCDESTROY);
    LRESULT Result = 0;

    if (!Data)
        return DefWindowProcW(Hwnd, Message, WParam, LParam);

    /* Handlers may detach themselves or others while they run */
    Handlers = Data->Handlers;
    Data->CallDepth++;

    for (auto Entry = Handlers.rbegin(); Entry != Handlers.rend(); ++Entry)
    {
        LRESULT HandlerResult = 0;

        if (!IsHandlerAttached(Data, *Entry))
            continue;

        /* A destroyed window still reaches every handler and the original procedure */
        if (Entry->Proc(Entry->Context, Hwnd, Message, WParam, LParam, &HandlerResult) &&
            !IsDestroying)
        {
            Data->CallDepth--;
            ReleaseIfUnused(Data, Hwnd);
            return HandlerResult;
        }
    }

    if (IsDestroying)
        Data->Handlers.clear();

    Result = CallPreviousProc(Data, Hwnd, Message, WParam, LParam);

    Data->CallDepth--;
    if (IsDestroying && !Data->CallDepth)
    {
        RemovePropW(Hwnd, ROSUI_ATTACH_PROPERTY);
        delete Data;
        return Result;
    }

    ReleaseIfUnused(Data, Hwnd);
    return Result;
}

static
BOOL
AttachHandler(
    _In_ HWND Hwnd,
    _In_ ATTACHWNDPROC Proc,
    _In_opt_ void* Context,
    _In_ bool IsAnsi)
{
    AttachedWindow* Data;
    LONG_PTR PreviousProc;

    if (!IsWindow(Hwnd) || !Proc)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Data = (AttachedWindow*)GetPropW(Hwnd, ROSUI_ATTACH_PROPERTY);
    if (!Data)
    {
        Data = new AttachedWindow();
        Data->IsAnsi = IsAnsi;
        Data->CallDepth = 0;

        if (!SetPropW(Hwnd, ROSUI_ATTACH_PROPERTY, Data))
        {
            delete Data;
            SetLastError(E_OUTOFMEMORY);
            return FALSE;
        }

        if (IsAnsi)
            PreviousProc = SetWindowLongPtrA(Hwnd, GWLP_WNDPROC, (LONG_PTR)AttachedWndProc);
        else
            PreviousProc = SetWindowLongPtrW(Hwnd, GWLP_WNDPROC, (LONG_PTR)AttachedWndProc);

        if (!PreviousProc)
        {
            RemovePropW(Hwnd, ROSUI_ATTACH_PROPERTY);
            delete Data;
            SetLastError(E_OUTOFMEMORY);
            return FALSE;
        }

        Data->PreviousProc = (WNDPROC)PreviousProc;
    }

    Data->Handlers.push_back({ Proc, Context });
    return TRUE;
}

DUSER_API
BOOL
WINAPI
AttachWndProcA(
    _In_ HWND Hwnd,
    _In_ ATTACHWNDPROC Proc,
    _In_opt_ void* Context)
{
    return AttachHandler(Hwnd, Proc, Context, true);
}

DUSER_API
BOOL
WINAPI
AttachWndProcW(
    _In_ HWND Hwnd,
    _In_ ATTACHWNDPROC Proc,
    _In_opt_ void* Context)
{
    return AttachHandler(Hwnd, Proc, Context, false);
}

DUSER_API
BOOL
WINAPI
DetachWndProc(
    _In_ HWND Hwnd,
    _In_ ATTACHWNDPROC Proc,
    _In_opt_ void* Context)
{
    AttachedWindow* Data = NULL;

    if (IsWindow(Hwnd))
        Data = (AttachedWindow*)GetPropW(Hwnd, ROSUI_ATTACH_PROPERTY);

    if (Data)
    {
        /* The newest matching attach goes first, like unwinding the chain */
        for (auto Entry = Data->Handlers.rbegin(); Entry != Data->Handlers.rend(); ++Entry)
        {
            if (Entry->Proc != Proc || Entry->Context != Context)
                continue;

            Data->Handlers.erase((++Entry).base());
            ReleaseIfUnused(Data, Hwnd);
            return TRUE;
        }
    }

    SetLastError(E_FAIL);
    return FALSE;
}

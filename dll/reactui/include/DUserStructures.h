/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Gadget message and initialization structures shared by duser and dui70
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

DECLARE_HANDLE(HGADGET);
DECLARE_HANDLE(HACTION);

/** @brief Header common to every gadget message. */
typedef struct tagGMSG
{
    ULONG Size;
    int Message;
    HGADGET Gadget;
} GMSG, *LPGMSG;

struct MethodMsg : GMSG
{
};

struct EventMsg : MethodMsg
{
    UINT Flags;
};

/** @brief DUSER_PAINT payload. */
struct PaintMsg : EventMsg
{
    DWORD Reserved1;
    BOOL UseGdiPlus;
    const RECT* Area;       /* gadget bounds in host client coordinates */
    const RECT* AreaToDraw; /* dirty rectangle of the current paint pass */
    HDC Dc;
    /* TODO: the original structure has more fields */
    HANDLE Reserved2;
};

/** @brief DUSER_SETFOCUS payload. */
struct ChangeFocusMsg : EventMsg
{
    BYTE FocusFlags;
    int Reserved1;
    int Reserved2;
    int Reserved3;
    HGADGET NewFocus;
    HGADGET OldFocus;
    int ElementLostFocus;
};

/** @brief Header common to all input events (GMSG_INPUT). */
struct InputMsg : EventMsg
{
    UINT Device;    /* DUSER_INPUT_DEVICE */
    UINT Code;      /* DUSER_INPUT_CODE */
    UINT Modifiers; /* DUSER_INPUT_MODIFIERS bitmask */
    int Time;
};

/** @brief Mouse input event (GMSG_MOUSE). */
struct MouseMsg : InputMsg
{
    POINT ClientPoint; /* cursor position in host window client pixels */
    BYTE Button;       /* GBUTTON_* */
    UINT MessageFlags; /* up/drag: nonzero while over the gadget that took the press */
};

/** @brief Mouse input with drag details; Delta is only set for drags. */
struct MouseDragMsg : MouseMsg
{
    SIZE Delta; /* cursor movement since the press, measured in the pressed gadget */
};

/** @brief Keyboard input event (GMSG_KEYBOARD). ch is the virtual key for down/up. */
struct KeyboardMsg : InputMsg
{
    WCHAR Character;
    USHORT RepeatCount;
    USHORT KeyFlags;
};

/** @brief DUSER_CHANGESTATE payload, sent to both the losing and the gaining gadget. */
struct ChangeStateMsg : EventMsg
{
    UINT Command;       /* DUSER_STATE_* */
    HGADGET GadgetSet;  /* gadget gaining the state, may be NULL */
    HGADGET GadgetLost; /* gadget losing the state, may be NULL */
};

/** @brief DUSER_GETDATA request. */
struct RequestData : EventMsg
{
    void* Result;
    int DataType;
    int Other;
};

/** @brief DUSER_GETPADDING request. */
struct GetPaddingMsg : EventMsg
{
    RECT* Result;
};

struct INITGADGET
{
    DWORD Size;
    UINT ThreadMode;
    UINT MessageMode;
    UINT Reserved1;
    HWND Reserved2;
};

typedef struct tagROOT_INFO
{
    DWORD Size;
    UINT Mask;
    UINT Options;
    UINT Surface;
    UINT DropTarget;
    BOOL MultiTouch;
    BOOL PreserveAlphaChannel;
    BOOL MouseInputFocus;
    BOOL SendAllPointerEvents;
    BOOL DoNotStealFocus;
    void* Data;
    HPALETTE Palette;
} ROOT_INFO;

/** @brief Passed to a GMA_ACTION callback each time the action fires. */
struct GMA_ACTIONINFO
{
    HACTION hact;
    void* pvData;
    float flDuration;
    float flProgress;
    int cEvent;
    int cPeriods;
    BOOL fFinished;
};

typedef void (CALLBACK* ACTIONPROC)(_In_ GMA_ACTIONINFO* ActionInfo);

/** @brief CreateAction description. cbSize is sizeof(GMA_ACTION). */
struct GMA_ACTION
{
    DWORD cbSize;
    float flDelay;
    float flDuration;
    float flPeriod;
    UINT cRepeat;
    DWORD dwPause;
    ACTIONPROC pfnProc;
    void* pvData;
};

typedef HRESULT (CALLBACK* GADGETPROC)(_In_ HGADGET Gadget, _In_opt_ void* GadgetData,
                                        _Inout_ EventMsg* Message);

struct CREATE_INFO
{
    void* GadgetData;
    GADGETPROC GadgetProc;
};

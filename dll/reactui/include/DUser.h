/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Public interface of the duser gadget engine
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#if defined(DUSER_EXPORTS)
#define DUSER_API __declspec(dllexport)
#else
#define DUSER_API __declspec(dllimport)
#endif

#include <Windows.h>
#include "DUserStructures.h"

/* Gadget message identifiers (GMSG::msg) */
#define DUSER_PAINT                 0x8002
#define DUSER_MOUSE                 0x8003
#define DUSER_SETFOCUS              0x8004
#define DUSER_CHANGESTATE           0x8005
#define DUSER_GETPADDING            0x8007

/* ChangeStateMsg::command values */
#define DUSER_STATE_KEYBOARDFOCUS   0
#define DUSER_STATE_MOUSEFOCUS      1

#define DUSER_GETDATA               0x83fb

/* Gadget procedure results */
#define DUSER_RESULT_UNHANDLED      0x40000
#define DUSER_RESULT_HANDLED        0x40001
#define DUSER_RESULT_HANDLED2       0x40002

/* Message classes a gadget asks to receive, see SetGadgetMessageFilter */
#define ROSUI_FILTER_NONE           0x00000000
#define ROSUI_FILTER_PAINT          0x00000001
#define ROSUI_FILTER_KEYBOARD       0x00000002
#define ROSUI_FILTER_MOUSE          0x00000004
#define ROSUI_FILTER_MOUSEMOVE      0x00000008
#define ROSUI_FILTER_STATE_CHANGE   0x00000010
#define ROSUI_FILTER_RECT_CHANGE    0x00000020
#define ROSUI_FILTER_STYLE_CHANGE   0x00000040
#define ROSUI_FILTER_ALL            0x0000007F

/* First event id; smaller ids are methods */
#define DUSER_EVENT_FIRST           0x8000

/* Sent while a gadget is deleted, see DestroyMsg */
#define DUSER_DESTROY               0x8001

/* DestroyMsg::code values */
#define ROSUI_DESTROY_START         1
#define ROSUI_DESTROY_FINAL         2

/* Sent to GS_ADAPTOR gadgets when their placement changes, see SyncAdaptorMsg */
#define DUSER_SYNCADAPTOR           0x8008

/* SyncAdaptorMsg::Code values */
#define ROSUI_SYNC_RECT             1
#define ROSUI_SYNC_XFORM            2
#define ROSUI_SYNC_STYLE            3
#define ROSUI_SYNC_PARENT           4

/* Gadget styles (GetGadgetStyle, SetGadgetStyle) */
#define GS_RELATIVE                 0x00000001
#define GS_VISIBLE                  0x00000002
#define GS_ENABLED                  0x00000004
#define GS_BUFFERED                 0x00000008
#define GS_ALLOWSUBCLASS            0x00000010
#define GS_KEYBOARDFOCUS            0x00000020
#define GS_MOUSEFOCUS               0x00000040
#define GS_CLIPINSIDE               0x00000080
#define GS_CLIPSIBLINGS             0x00000100
#define GS_HREDRAW                  0x00000200
#define GS_VREDRAW                  0x00000400
#define GS_OPAQUE                   0x00000800
#define GS_ZEROORIGIN               0x00001000
#define GS_CUSTOMHITTEST            0x00002000
#define GS_ADAPTOR                  0x00004000
#define GS_CACHED                   0x00008000
#define GS_DEEPPAINTSTATE           0x00010000
#define ROSUI_GS_LAYERED            0x00080000
#define ROSUI_GS_VALID_MASK         0x001BFFFF

/* Gadget flags (GetGadgetFlags, SetGadgetFlags) */
#define ROSUI_GADGET_FLAG_PUSHED_OPACITY    0x00004000
#define ROSUI_GADGET_FLAG_VALID_MASK        0x0007FFFF

/* GetGadget navigation */
#define GGET_PARENT                 0
#define GGET_NEXT                   1
#define GGET_PREV                   2
#define GGET_TOPCHILD               3
#define GGET_BOTTOMCHILD            4
#define GGET_ROOT                   5

/* SetGadgetOrder and SetGadgetParent placement */
#define GORDER_ANY                  0
#define GORDER_BEFORE               1
#define GORDER_BEHIND               2
#define GORDER_TOP                  3
#define GORDER_BOTTOM               4
#define GORDER_FORWARD              5
#define GORDER_BACKWARD             6

/* EnumGadgets flags */
#define ROSUI_GENUM_CURRENT         0x00000001
#define ROSUI_GENUM_SIBLINGS        0x00000002
#define ROSUI_GENUM_SHALLOWCHILDREN 0x00000004
#define ROSUI_GENUM_CHILDREN        0x00000008
#define ROSUI_GENUM_DEEPCHILDREN    0x00000010
#define ROSUI_GENUM_UNSUPPORTED     0x00000020
#define ROSUI_GENUM_VALID_MASK      0x0000003F

/* BUFFER_INFO::mask */
#define ROSUI_BIM_STYLE             0x00000001
#define ROSUI_BIM_ALPHA             0x00000002
#define ROSUI_BIM_FILL              0x00000004
#define ROSUI_BIM_VALID_MASK        0x00000007

/* LAYER_INFO::mask */
#define ROSUI_LIM_VISUAL            0x00000001
#define ROSUI_LIM_ZORDER            0x00000002
#define ROSUI_LIM_CONTENT           0x00000004
#define ROSUI_LIM_CONTENTFLAG       0x00000008
#define ROSUI_LIM_PERSPECTIVE       0x00000010
#define ROSUI_LIM_PERSPECTIVEDEGREE 0x00000020
#define ROSUI_LIM_DEPTH             0x00000040
#define ROSUI_LIM_HARDWARE          0x00000080
#define ROSUI_LIM_VALID_MASK        0x000000FF

/* ROOT_INFO::mask */
#define ROSUI_RIM_OPTIONS           0x00000001
#define ROSUI_RIM_SURFACE           0x00000002
#define ROSUI_RIM_PALETTE           0x00000004
#define ROSUI_RIM_DROPTARGET        0x00000008
#define ROSUI_RIM_MULTITOUCH        0x00000010
#define ROSUI_RIM_PRESERVEALPHA     0x00000020
#define ROSUI_RIM_MOUSEINPUTFOCUS   0x00000040
#define ROSUI_RIM_SENDALLPOINTER    0x00000080
#define ROSUI_RIM_DONOTSTEALFOCUS   0x00000100
#define ROSUI_RIM_VALID_MASK        0x000001FF

/* FGM_INFO::flags */
#define ROSUI_FGM_VALID_MASK        0x00000001

/* UtilBuildFont flags */
#define ROSUI_FONT_BOLD             0x00000001
#define ROSUI_FONT_ITALIC           0x00000002
#define ROSUI_FONT_UNDERLINE        0x00000004
#define ROSUI_FONT_STRIKEOUT        0x00000008
#define ROSUI_FONT_SCREENDPI        0x00000010

/* InitGadgetComponent components */
#define ROSUI_COMPONENT_FIRST       1
#define ROSUI_COMPONENT_LAST        3

/* DUserFindClass version */
#define ROSUI_CLASS_VERSION         1

/* Error codes reported through SetLastError */
#define ROSUI_E_NOCONTEXT           ((HRESULT)0x80040014L)
#define ROSUI_E_MESSAGENOTFOUND     ((HRESULT)0x80040032L)
#define ROSUI_E_NOTBUFFERED         ((HRESULT)0x8004003CL)
#define ROSUI_E_NOTLAYERED          ((HRESULT)0x8004003DL)
#define ROSUI_E_CLASSNOTFOUND       ((HRESULT)0x8004005AL)
#define ROSUI_E_STARTDESTROY        ((HRESULT)0x80040046L)

/* Standard color indices (GetStdColorI and friends) */
enum ROSUI_STDCOLOR
{
    ROSUI_STDCOLOR_ALICEBLUE,
    ROSUI_STDCOLOR_ANTIQUEWHITE,
    ROSUI_STDCOLOR_AQUA,
    ROSUI_STDCOLOR_AQUAMARINE,
    ROSUI_STDCOLOR_AZURE,
    ROSUI_STDCOLOR_BEIGE,
    ROSUI_STDCOLOR_BISQUE,
    ROSUI_STDCOLOR_BLACK,
    ROSUI_STDCOLOR_BLANCHEDALMOND,
    ROSUI_STDCOLOR_BLUE,
    ROSUI_STDCOLOR_BLUEVIOLET,
    ROSUI_STDCOLOR_BROWN,
    ROSUI_STDCOLOR_BURLYWOOD,
    ROSUI_STDCOLOR_CADETBLUE,
    ROSUI_STDCOLOR_CHARTREUSE,
    ROSUI_STDCOLOR_CHOCOLATE,
    ROSUI_STDCOLOR_CORAL,
    ROSUI_STDCOLOR_CORNFLOWERBLUE,
    ROSUI_STDCOLOR_CORNSILK,
    ROSUI_STDCOLOR_CRIMSON,
    ROSUI_STDCOLOR_CYAN,
    ROSUI_STDCOLOR_DARKBLUE,
    ROSUI_STDCOLOR_DARKCYAN,
    ROSUI_STDCOLOR_DARKGOLDENROD,
    ROSUI_STDCOLOR_DARKGRAY,
    ROSUI_STDCOLOR_DARKGREEN,
    ROSUI_STDCOLOR_DARKKHAKI,
    ROSUI_STDCOLOR_DARKMAGENTA,
    ROSUI_STDCOLOR_DARKOLIVEGREEN,
    ROSUI_STDCOLOR_DARKORANGE,
    ROSUI_STDCOLOR_DARKORCHID,
    ROSUI_STDCOLOR_DARKRED,
    ROSUI_STDCOLOR_DARKSALMON,
    ROSUI_STDCOLOR_DARKSEAGREEN,
    ROSUI_STDCOLOR_DARKSLATEBLUE,
    ROSUI_STDCOLOR_DARKSLATEGRAY,
    ROSUI_STDCOLOR_DARKTURQUOISE,
    ROSUI_STDCOLOR_DARKVIOLET,
    ROSUI_STDCOLOR_DEEPPINK,
    ROSUI_STDCOLOR_DEEPSKYBLUE,
    ROSUI_STDCOLOR_DIMGRAY,
    ROSUI_STDCOLOR_DODGERBLUE,
    ROSUI_STDCOLOR_FIREBRICK,
    ROSUI_STDCOLOR_FLORALWHITE,
    ROSUI_STDCOLOR_FORESTGREEN,
    ROSUI_STDCOLOR_FUCHSIA,
    ROSUI_STDCOLOR_GAINSBORO,
    ROSUI_STDCOLOR_GHOSTWHITE,
    ROSUI_STDCOLOR_GOLD,
    ROSUI_STDCOLOR_GOLDENROD,
    ROSUI_STDCOLOR_GRAY,
    ROSUI_STDCOLOR_GREEN,
    ROSUI_STDCOLOR_GREENYELLOW,
    ROSUI_STDCOLOR_HONEYDEW,
    ROSUI_STDCOLOR_HOTPINK,
    ROSUI_STDCOLOR_INDIANRED,
    ROSUI_STDCOLOR_INDIGO,
    ROSUI_STDCOLOR_IVORY,
    ROSUI_STDCOLOR_KHAKI,
    ROSUI_STDCOLOR_LAVENDER,
    ROSUI_STDCOLOR_LAVENDERBLUSH,
    ROSUI_STDCOLOR_LAWNGREEN,
    ROSUI_STDCOLOR_LEMONCHIFFON,
    ROSUI_STDCOLOR_LIGHTBLUE,
    ROSUI_STDCOLOR_LIGHTCORAL,
    ROSUI_STDCOLOR_LIGHTCYAN,
    ROSUI_STDCOLOR_LIGHTGOLDENRODYELLOW,
    ROSUI_STDCOLOR_LIGHTGREEN,
    ROSUI_STDCOLOR_LIGHTGREY,
    ROSUI_STDCOLOR_LIGHTPINK,
    ROSUI_STDCOLOR_LIGHTSALMON,
    ROSUI_STDCOLOR_LIGHTSEAGREEN,
    ROSUI_STDCOLOR_LIGHTSKYBLUE,
    ROSUI_STDCOLOR_LIGHTSLATEGRAY,
    ROSUI_STDCOLOR_LIGHTSTEELBLUE,
    ROSUI_STDCOLOR_LIGHTYELLOW,
    ROSUI_STDCOLOR_LIME,
    ROSUI_STDCOLOR_LIMEGREEN,
    ROSUI_STDCOLOR_LINEN,
    ROSUI_STDCOLOR_MAGENTA,
    ROSUI_STDCOLOR_MAROON,
    ROSUI_STDCOLOR_MEDIUMAQUAMARINE,
    ROSUI_STDCOLOR_MEDIUMBLUE,
    ROSUI_STDCOLOR_MEDIUMORCHID,
    ROSUI_STDCOLOR_MEDIUMPURPLE,
    ROSUI_STDCOLOR_MEDIUMSEAGREEN,
    ROSUI_STDCOLOR_MEDIUMSLATEBLUE,
    ROSUI_STDCOLOR_MEDIUMSPRINGGREEN,
    ROSUI_STDCOLOR_MEDIUMTURQUOISE,
    ROSUI_STDCOLOR_MEDIUMVIOLETRED,
    ROSUI_STDCOLOR_MIDNIGHTBLUE,
    ROSUI_STDCOLOR_MINTCREAM,
    ROSUI_STDCOLOR_MISTYROSE,
    ROSUI_STDCOLOR_MOCCASIN,
    ROSUI_STDCOLOR_NAVAJOWHITE,
    ROSUI_STDCOLOR_NAVY,
    ROSUI_STDCOLOR_OLDLACE,
    ROSUI_STDCOLOR_OLIVE,
    ROSUI_STDCOLOR_OLIVEDRAB,
    ROSUI_STDCOLOR_ORANGE,
    ROSUI_STDCOLOR_ORANGERED,
    ROSUI_STDCOLOR_ORCHID,
    ROSUI_STDCOLOR_PALEGOLDENROD,
    ROSUI_STDCOLOR_PALEGREEN,
    ROSUI_STDCOLOR_PALETURQUOISE,
    ROSUI_STDCOLOR_PALEVIOLETRED,
    ROSUI_STDCOLOR_PAPAYAWHIP,
    ROSUI_STDCOLOR_PEACHPUFF,
    ROSUI_STDCOLOR_PERU,
    ROSUI_STDCOLOR_PINK,
    ROSUI_STDCOLOR_PLUM,
    ROSUI_STDCOLOR_POWDERBLUE,
    ROSUI_STDCOLOR_PURPLE,
    ROSUI_STDCOLOR_RED,
    ROSUI_STDCOLOR_ROSYBROWN,
    ROSUI_STDCOLOR_ROYALBLUE,
    ROSUI_STDCOLOR_SADDLEBROWN,
    ROSUI_STDCOLOR_SALMON,
    ROSUI_STDCOLOR_SANDYBROWN,
    ROSUI_STDCOLOR_SEAGREEN,
    ROSUI_STDCOLOR_SEASHELL,
    ROSUI_STDCOLOR_SIENNA,
    ROSUI_STDCOLOR_SILVER,
    ROSUI_STDCOLOR_SKYBLUE,
    ROSUI_STDCOLOR_SLATEBLUE,
    ROSUI_STDCOLOR_SLATEGRAY,
    ROSUI_STDCOLOR_SNOW,
    ROSUI_STDCOLOR_SPRINGGREEN,
    ROSUI_STDCOLOR_STEELBLUE,
    ROSUI_STDCOLOR_TAN,
    ROSUI_STDCOLOR_TEAL,
    ROSUI_STDCOLOR_THISTLE,
    ROSUI_STDCOLOR_TOMATO,
    ROSUI_STDCOLOR_TURQUOISE,
    ROSUI_STDCOLOR_VIOLET,
    ROSUI_STDCOLOR_WHEAT,
    ROSUI_STDCOLOR_WHITE,
    ROSUI_STDCOLOR_WHITESMOKE,
    ROSUI_STDCOLOR_YELLOW,
    ROSUI_STDCOLOR_YELLOWGREEN,
    ROSUI_STDCOLOR_COUNT
};

/* Registered message and property identifiers */
typedef int MSGID;
typedef int PRID;

DECLARE_HANDLE(HCLASS);

/** @brief DUSER_DESTROY payload. */
struct DestroyMsg : EventMsg
{
    UINT Code;              /* ROSUI_DESTROY_* */
};

/** @brief DUSER_SYNCADAPTOR payload. */
struct SyncAdaptorMsg : EventMsg
{
    UINT Code;              /* ROSUI_SYNC_* */
};

/** @brief Offscreen buffer settings of a GS_BUFFERED gadget. */
typedef struct tagBUFFER_INFO
{
    DWORD Size;
    UINT Mask;              /* ROSUI_BIM_* */
    UINT Style;
    BYTE Alpha;
    COLORREF Fill;
} BUFFER_INFO;

/** @brief Composition layer settings of a layered gadget. */
typedef struct tagLAYER_INFO
{
    DWORD Size;
    UINT Mask;              /* ROSUI_LIM_* */
    DWORD VisualProperty0;
    DWORD VisualProperty1;
    UINT ZOrder;
    struct IUnknown* Content;
    BYTE ContentFlag;
    float PerspectiveX;
    float PerspectiveY;
    float PerspectiveDegree;
    float Depth;
    BYTE IsPerspectiveRelative;
    BYTE IsHardware;
} LAYER_INFO;

/** @brief One entry of a FireGadgetMessages batch. */
typedef struct tagFGM_INFO
{
    GMSG* Message;
    UINT Flags;             /* ROSUI_FGM_VALID_MASK */
    HRESULT Result;         /* filled in by FireGadgetMessages */
    HGADGET Target;         /* resolved destination, filled in by FireGadgetMessages */
} FGM_INFO;

/** @brief Procedure chained in front of a window by AttachWndProc, TRUE if handled. */
typedef BOOL (CALLBACK* ATTACHWNDPROC)(_In_opt_ void* Context, _In_ HWND Hwnd, _In_ UINT Message,
                                       _In_ WPARAM WParam, _In_ LPARAM LParam,
                                       _Out_ LRESULT* Result);

/** @brief EnumGadgets callback, FALSE stops the walk. */
typedef BOOL (CALLBACK* GADGETENUMPROC)(_In_ HGADGET Gadget, _In_opt_ void* Data);

struct GANI_DESC;
struct GTRANS_DESC;
struct GMA_ACTION;
struct GMSG_QUERYHITTEST;
struct TransitionStoryboardInfo;

namespace Gdiplus
{
class Brush;
class Pen;
class Color;
}

/* DirectUser message class system */
namespace DUser
{

class Gadget
{
public:
    struct ConstructInfo;
};

typedef HRESULT (CALLBACK* ConstructProc)(_In_ UINT Command, _In_ HCLASS Class,
                                          _In_ Gadget* Object, _In_opt_ void* Data);
typedef HRESULT (CALLBACK* PromoteProc)(_In_ ConstructProc Construct, _In_ HCLASS Class,
                                        _In_ Gadget* Object,
                                        _In_opt_ Gadget::ConstructInfo* Info);
typedef HCLASS (CALLBACK* DemoteProc)(_In_ HCLASS Class, _In_ Gadget* Object,
                                      _In_opt_ void* Data);

struct MessageInfoGuts
{
    void* Method;
    LPCWSTR Name;
};

struct MessageInfoStub
{
    int SlotOffset;
    LPCWSTR Name;
};

/** @brief Implementation side of a message class (DUserRegisterGuts). */
struct MessageClassGuts
{
    DWORD Size;
    DWORD Version;
    LPCWSTR ClassName;
    LPCWSTR SuperName;
    const MessageInfoGuts* Messages;
    int MessageCount;
    PromoteProc Promote;
    DemoteProc Demote;
    HCLASS NewClass;        /* filled in on registration */
    HCLASS SuperClass;      /* filled in on registration */
};

/** @brief Caller side of a message class (DUserRegisterStub). */
struct MessageClassStub
{
    DWORD Size;
    DWORD Version;
    LPCWSTR ClassName;
    MessageInfoStub* Messages;
    int MessageCount;
};

/** @brief Super-class view of a message class (DUserRegisterSuper). */
struct MessageClassSuper
{
    DWORD Size;
    DWORD Version;
    LPCWSTR ClassName;
    const void* MethodTable;
};

} // namespace DUser

#ifdef __cplusplus
extern "C" {
#endif

DUSER_API
BOOL
WINAPI
DUserFlushDeferredMessages();

DUSER_API
BOOL
WINAPI
DUserFlushMessages();

DUSER_API
HGADGET
WINAPI
CreateGadget(
    _In_opt_ HWND Parent,
    _In_ UINT Flags,
    _In_ GADGETPROC GadgetProc,
    _In_opt_ void* GadgetData);

DUSER_API
BOOL
WINAPI
InvalidateGadget(
    _In_ HGADGET Gadget);

DUSER_API
HWND
WINAPI
InitGadgets(
    _In_opt_ INITGADGET* Init);

DUSER_API
BOOL
WINAPI
SetGadgetStyle(
    _In_ HGADGET Gadget,
    _In_ UINT Style,
    _In_ UINT Mask);

DUSER_API
BOOL
WINAPI
SetGadgetMessageFilter(
    _In_ HGADGET Gadget,
    _In_opt_ void* Cookie,
    _In_ UINT NewFilter,
    _In_ UINT Mask);

DUSER_API
BOOL
WINAPI
SetGadgetRootInfo(
    _In_ HGADGET Gadget,
    _In_ const ROOT_INFO* Info);

DUSER_API
BOOL
WINAPI
SetGadgetParent(
    _In_ HGADGET Gadget,
    _In_opt_ HGADGET NewParent,
    _In_opt_ HGADGET Sibling,
    _In_ UINT OrderCommand);

DUSER_API
BOOL
WINAPI
SetGadgetRect(
    _In_ HGADGET Gadget,
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height,
    _In_ UINT Flags);

DUSER_API
BOOL
WINAPI
GetGadgetRect(
    _In_opt_ HGADGET Gadget,
    _Out_opt_ RECT* Result,
    _In_ UINT Flags);

DUSER_API
BOOL
WINAPI
SetGadgetAnimating(
    _In_ HGADGET Gadget,
    _In_ BOOL IsAnimating);

DUSER_API
BOOL
WINAPI
SetGadgetVisible(
    _In_opt_ HGADGET Gadget,
    _In_ BOOL IsVisible);

DUSER_API
BOOL
WINAPI
SetGadgetFocus(
    _In_opt_ HGADGET Gadget);

/* Module */

DUSER_API
HMODULE
WINAPI
GetDUserModule();

DUSER_API
BOOL
WINAPI
InitGadgetComponent(
    _In_ UINT Component);

/* Gadget tree */

DUSER_API
BOOL
WINAPI
DeleteHandle(
    _In_opt_ HANDLE Handle);

DUSER_API
BOOL
WINAPI
IsStartDelete(
    _In_opt_ HANDLE Handle,
    _Out_ BOOL* IsStarted);

DUSER_API
BOOL
WINAPI
IsInsideContext(
    _In_opt_ HGADGET Gadget);

DUSER_API
HGADGET
WINAPI
GetGadget(
    _In_ HGADGET Gadget,
    _In_ UINT Command);

DUSER_API
BOOL
WINAPI
SetGadgetOrder(
    _In_ HGADGET Gadget,
    _In_opt_ HGADGET Other,
    _In_ UINT Command);

DUSER_API
BOOL
WINAPI
EnumGadgets(
    _In_ HGADGET Gadget,
    _In_ GADGETENUMPROC EnumProc,
    _In_opt_ void* Data,
    _In_ UINT Flags);

DUSER_API
HGADGET
WINAPI
FindGadgetFromPoint(
    _In_ HGADGET Gadget,
    _In_ POINT Point,
    _In_ UINT Style,
    _Out_opt_ POINT* ClientPoint);

DUSER_API
BOOL
WINAPI
MapGadgetPoints(
    _In_ HGADGET From,
    _In_ HGADGET To,
    _Inout_updates_(Count) POINT* Points,
    _In_ UINT Count);

DUSER_API
BOOL
WINAPI
IsGadgetParentChainStyle(
    _In_ HGADGET Gadget,
    _In_ UINT Style,
    _Out_ BOOL* Result,
    _Reserved_ UINT Flags);

DUSER_API
BOOL
WINAPI
DrawGadgetTree(
    _In_ HGADGET Gadget,
    _In_ HDC Hdc,
    _In_opt_ const RECT* DrawRect,
    _In_ UINT Flags);

DUSER_API
BOOL
WINAPI
GetGadgetBitmap(
    _In_ HGADGET Gadget,
    _Outptr_result_maybenull_ HBITMAP* Bitmap,
    _Out_ RECT* BitmapRect);

/* Gadget state */

DUSER_API
UINT
WINAPI
GetGadgetStyle(
    _In_ HGADGET Gadget);

DUSER_API
UINT
WINAPI
GetGadgetFlags(
    _In_ HGADGET Gadget);

DUSER_API
BOOL
WINAPI
SetGadgetFlags(
    _In_ HGADGET Gadget,
    _In_ UINT Flags,
    _In_ UINT Mask);

DUSER_API
UINT
WINAPI
GetGadgetMessageFilter(
    _In_ HGADGET Gadget,
    _In_opt_ void* Cookie);

DUSER_API
BOOL
WINAPI
GetGadgetSize(
    _In_ HGADGET Gadget,
    _Out_ SIZE* Size);

DUSER_API
BOOL
WINAPI
GetGadgetRgn(
    _In_ HGADGET Gadget,
    _In_ UINT RegionType,
    _In_ HRGN Region,
    _In_ UINT Flags);

DUSER_API
BOOL
WINAPI
GetGadgetRotation(
    _In_ HGADGET Gadget,
    _Out_ float* Angle);

DUSER_API
BOOL
WINAPI
SetGadgetRotation(
    _In_ HGADGET Gadget,
    _In_ float Angle);

DUSER_API
BOOL
WINAPI
GetGadgetScale(
    _In_ HGADGET Gadget,
    _Out_ float* ScaleX,
    _Out_ float* ScaleY);

DUSER_API
BOOL
WINAPI
SetGadgetScale(
    _In_ HGADGET Gadget,
    _In_ float ScaleX,
    _In_ float ScaleY);

DUSER_API
BOOL
WINAPI
GetGadgetCenterPoint(
    _In_ HGADGET Gadget,
    _Out_ float* CenterX,
    _Out_ float* CenterY);

DUSER_API
BOOL
WINAPI
SetGadgetCenterPoint(
    _In_ HGADGET Gadget,
    _In_ float CenterX,
    _In_ float CenterY);

DUSER_API
BOOL
WINAPI
SetGadgetFillI(
    _In_ HGADGET Gadget,
    _In_opt_ HBRUSH Brush,
    _In_ BYTE Alpha,
    _In_ int BrushWidth,
    _In_ int BrushHeight);

DUSER_API
BOOL
WINAPI
SetGadgetFillF(
    _In_ HGADGET Gadget,
    _In_opt_ Gdiplus::Brush* Brush);

DUSER_API
BOOL
WINAPI
GetGadgetBufferInfo(
    _In_ HGADGET Gadget,
    _Inout_ BUFFER_INFO* Info);

DUSER_API
BOOL
WINAPI
SetGadgetBufferInfo(
    _In_ HGADGET Gadget,
    _In_ const BUFFER_INFO* Info);

DUSER_API
BOOL
WINAPI
GetGadgetLayerInfo(
    _In_ HGADGET Gadget,
    _Inout_ LAYER_INFO* Info);

DUSER_API
BOOL
WINAPI
SetGadgetLayerInfo(
    _In_ HGADGET Gadget,
    _In_ const LAYER_INFO* Info);

DUSER_API
BOOL
WINAPI
GetGadgetRootInfo(
    _In_ HGADGET Gadget,
    _Inout_ ROOT_INFO* Info);

DUSER_API
BOOL
WINAPI
UtilSetBackground(
    _In_ HGADGET Gadget,
    _In_opt_ HBRUSH Brush);

/* Focus and capture */

DUSER_API
HGADGET
WINAPI
GetGadgetFocus();

DUSER_API
BOOL
WINAPI
SetGadgetFocusEx(
    _In_opt_ HGADGET Gadget,
    _In_ UINT Command);

DUSER_API
BOOL
WINAPI
ReleaseMouseCapture(
    _In_ HGADGET Gadget);

/* Tickets */

DUSER_API
DWORD
WINAPI
GetGadgetTicket(
    _In_ HGADGET Gadget);

DUSER_API
HGADGET
WINAPI
LookupGadgetTicket(
    _In_ DWORD Ticket);

/* Properties */

DUSER_API
PRID
WINAPI
RegisterGadgetProperty(
    _In_ const GUID* Id);

DUSER_API
BOOL
WINAPI
UnregisterGadgetProperty(
    _In_ const GUID* Id);

DUSER_API
BOOL
WINAPI
GetGadgetProperty(
    _In_ HGADGET Gadget,
    _In_ PRID Property,
    _Outptr_result_maybenull_ void** Value);

DUSER_API
BOOL
WINAPI
SetGadgetProperty(
    _In_ HGADGET Gadget,
    _In_ PRID Property,
    _In_opt_ void* Value);

DUSER_API
BOOL
WINAPI
RemoveGadgetProperty(
    _In_ HGADGET Gadget,
    _In_ PRID Property);

DUSER_API
PRID
WINAPI
DUserGetAlphaPRID();

DUSER_API
PRID
WINAPI
DUserGetRectPRID();

DUSER_API
PRID
WINAPI
DUserGetRotatePRID();

DUSER_API
PRID
WINAPI
DUserGetScalePRID();

/* Messages */

DUSER_API
MSGID
WINAPI
RegisterGadgetMessage(
    _In_ const GUID* Id);

DUSER_API
MSGID
WINAPI
RegisterGadgetMessageString(
    _In_z_ LPCWSTR Name);

DUSER_API
BOOL
WINAPI
UnregisterGadgetMessage(
    _In_ const GUID* Id);

DUSER_API
BOOL
WINAPI
UnregisterGadgetMessageString(
    _In_z_ LPCWSTR Name);

DUSER_API
BOOL
WINAPI
FindGadgetMessages(
    _In_reads_(Count) const GUID** Ids,
    _Out_writes_(Count) MSGID* Messages,
    _In_ int Count);

DUSER_API
BOOL
WINAPI
AddGadgetMessageHandler(
    _In_ HGADGET Gadget,
    _In_ MSGID Message,
    _In_ HGADGET Handler);

DUSER_API
BOOL
WINAPI
RemoveGadgetMessageHandler(
    _In_ HGADGET Gadget,
    _In_ MSGID Message,
    _In_ HGADGET Handler);

DUSER_API
HRESULT
WINAPI
DUserSendEvent(
    _Inout_ GMSG* Event,
    _In_ UINT Flags);

DUSER_API
HRESULT
WINAPI
DUserPostEvent(
    _In_ const GMSG* Event,
    _In_ UINT Flags);

DUSER_API
HRESULT
WINAPI
DUserSendMethod(
    _Inout_ MethodMsg* Method);

DUSER_API
HRESULT
WINAPI
DUserPostMethod(
    _In_ const GMSG* Method);

DUSER_API
BOOL
WINAPI
FireGadgetMessages(
    _Inout_updates_(Count) FGM_INFO* Messages,
    _In_ int Count,
    _In_ UINT QueueId);

DUSER_API
BOOL
WINAPI
ForwardGadgetMessage(
    _In_ HGADGET Root,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result);

DUSER_API
BOOL
WINAPI
GetMessageExA(
    _Out_ LPMSG Message,
    _In_opt_ HWND Hwnd,
    _In_ UINT FilterMin,
    _In_ UINT FilterMax);

DUSER_API
BOOL
WINAPI
GetMessageExW(
    _Out_ LPMSG Message,
    _In_opt_ HWND Hwnd,
    _In_ UINT FilterMin,
    _In_ UINT FilterMax);

DUSER_API
BOOL
WINAPI
PeekMessageExA(
    _Out_ LPMSG Message,
    _In_opt_ HWND Hwnd,
    _In_ UINT FilterMin,
    _In_ UINT FilterMax,
    _In_ UINT RemoveFlags);

DUSER_API
BOOL
WINAPI
PeekMessageExW(
    _Out_ LPMSG Message,
    _In_opt_ HWND Hwnd,
    _In_ UINT FilterMin,
    _In_ UINT FilterMax,
    _In_ UINT RemoveFlags);

DUSER_API
BOOL
WINAPI
WaitMessageEx();

/* Window procedure chaining */

DUSER_API
BOOL
WINAPI
AttachWndProcA(
    _In_ HWND Hwnd,
    _In_ ATTACHWNDPROC Proc,
    _In_opt_ void* Context);

DUSER_API
BOOL
WINAPI
AttachWndProcW(
    _In_ HWND Hwnd,
    _In_ ATTACHWNDPROC Proc,
    _In_opt_ void* Context);

DUSER_API
BOOL
WINAPI
DetachWndProc(
    _In_ HWND Hwnd,
    _In_ ATTACHWNDPROC Proc,
    _In_opt_ void* Context);

DUSER_API
BOOL
WINAPI
DisableContainerHwnd(
    _In_ HWND Hwnd);

/* Message classes */

DUSER_API
HCLASS
WINAPI
DUserRegisterGuts(
    _Inout_ DUser::MessageClassGuts* Guts);

DUSER_API
HCLASS
WINAPI
DUserRegisterStub(
    _Inout_ DUser::MessageClassStub* Stub);

DUSER_API
HCLASS
WINAPI
DUserRegisterSuper(
    _Inout_ DUser::MessageClassSuper* Super);

DUSER_API
HCLASS
WINAPI
DUserFindClass(
    _In_z_ LPCWSTR Name,
    _In_ DWORD Version);

DUSER_API
DUser::Gadget*
WINAPI
DUserBuildGadget(
    _In_ HCLASS Class,
    _In_opt_ DUser::Gadget::ConstructInfo* Info);

DUSER_API
DUser::Gadget*
WINAPI
DUserCastClass(
    _In_opt_ DUser::Gadget* Object,
    _In_ HCLASS Class);

DUSER_API
DUser::Gadget*
WINAPI
DUserCastDirect(
    _In_opt_ HGADGET Gadget);

DUSER_API
HGADGET
WINAPI
DUserCastHandle(
    _In_opt_ DUser::Gadget* Object);

DUSER_API
BOOL
WINAPI
DUserInstanceOf(
    _In_opt_ DUser::Gadget* Object,
    _In_ HCLASS Class);

DUSER_API
void*
WINAPI
DUserGetGutsData(
    _In_opt_ DUser::Gadget* Object,
    _In_ HCLASS Class);

DUSER_API
HRESULT
WINAPI
DUserDeleteGadget(
    _In_opt_ DUser::Gadget* Object);

/* Standard colors */

DUSER_API
COLORREF
WINAPI
GetStdColorI(
    _In_ UINT Color);

DUSER_API
LPCWSTR
WINAPI
GetStdColorName(
    _In_ UINT Color);

DUSER_API
UINT
WINAPI
FindStdColor(
    _In_opt_z_ LPCWSTR Name);

DUSER_API
HBRUSH
WINAPI
GetStdColorBrushI(
    _In_ UINT Color);

DUSER_API
Gdiplus::Brush*
WINAPI
GetStdColorBrushF(
    _In_ UINT Color);

DUSER_API
HPEN
WINAPI
GetStdColorPenI(
    _In_ UINT Color);

DUSER_API
Gdiplus::Pen*
WINAPI
GetStdColorPenF(
    _In_ UINT Color);

DUSER_API
HPALETTE
WINAPI
GetStdPalette();

/* Drawing helpers */

DUSER_API
BOOL
WINAPI
UtilDrawBlendRect(
    _In_ HDC Hdc,
    _In_ const RECT* DrawRect,
    _In_ HBRUSH Brush,
    _In_ BYTE Alpha,
    _In_ int BrushWidth,
    _In_ int BrushHeight);

DUSER_API
BOOL
WINAPI
UtilDrawOutlineRect(
    _In_ HDC Hdc,
    _In_ const RECT* DrawRect,
    _In_ HBRUSH Brush,
    _In_ int Thickness);

DUSER_API
HFONT
WINAPI
UtilBuildFont(
    _In_z_ LPCWSTR FaceName,
    _In_ int DeciPointSize,
    _In_ UINT Flags,
    _In_opt_ HDC Hdc);

DUSER_API
COLORREF
WINAPI
UtilGetColor(
    _In_ HBITMAP Bitmap,
    _In_opt_ const POINT* Point);

/* DirectWrite render target cache */

DUSER_API
BOOL
WINAPI
CacheDWriteRenderTarget(
    _In_opt_ IUnknown* RenderTarget);

DUSER_API
BOOL
WINAPI
GetCachedDWriteRenderTarget(
    _In_ REFIID InterfaceId,
    _Outptr_result_maybenull_ void** RenderTarget);

/* Actions */

DUSER_API
HACTION
WINAPI
CreateAction(
    _In_ const GMA_ACTION* Action);

DUSER_API
BOOL
WINAPI
GetActionTimeslice(
    _Out_ DWORD* Timeslice);

DUSER_API
BOOL
WINAPI
SetActionTimeslice(
    _In_ DWORD Timeslice);

/* Animations, transitions and composition */

DUSER_API
BOOL
WINAPI
BuildAnimation(
    _In_ UINT AnimationId,
    _In_ int Version,
    _In_ GANI_DESC* Desc,
    _In_ REFIID InterfaceId,
    _Outptr_result_maybenull_ void** Animation);

DUSER_API
BOOL
WINAPI
BuildInterpolation(
    _In_ UINT InterpolationId,
    _In_ int Version,
    _In_ REFIID InterfaceId,
    _Outptr_result_maybenull_ void** Interpolation);

DUSER_API
BOOL
WINAPI
GetGadgetAnimation(
    _In_ HGADGET Gadget,
    _In_ int AnimationId,
    _In_ REFIID InterfaceId,
    _Outptr_result_maybenull_ void** Animation);

DUSER_API
void
WINAPI
DUserStopAnimation(
    _In_opt_ DUser::Gadget* Subject,
    _In_ PRID Animation);

DUSER_API
BOOL
WINAPI
DUserStopPVLAnimation(
    _In_ UINT Command,
    _In_ HGADGET Gadget,
    _In_ UINT Property,
    _In_ bool IsComplete);

DUSER_API
BOOL
WINAPI
GetFinalAnimatingPosition(
    _In_ HGADGET Gadget,
    _Out_ POINT* Position,
    _In_ bool IsClientRelative);

DUSER_API
BOOL
WINAPI
ScheduleGadgetTransitions(
    _In_ UINT First,
    _In_ UINT Count,
    _In_reads_opt_(Count) GTRANS_DESC* Transitions,
    _In_opt_ HGADGET Gadget,
    _Out_opt_ TransitionStoryboardInfo* Storyboard);

DUSER_API
BOOL
WINAPI
SetTransitionVisualProperties(
    _In_ UINT First,
    _In_ UINT Count,
    _In_reads_opt_(Count) GTRANS_DESC* Transitions);

DUSER_API
BOOL
WINAPI
EnsureGadgetTransInitialized();

DUSER_API
BOOL
WINAPI
EnsureAnimationsEnabled();

DUSER_API
BOOL
WINAPI
GadgetTransCompositionChanged(
    _In_ HGADGET Root);

DUSER_API
BOOL
WINAPI
GadgetTransSettingChanged();

DUSER_API
BOOL
WINAPI
ChangeCurrentAnimationScenario(
    _In_ bool IsEntering,
    _In_opt_ const GUID* Scenario);

DUSER_API
BOOL
WINAPI
BeginHideInputPaneAnimation();

DUSER_API
BOOL
WINAPI
BeginShowInputPaneAnimation();

DUSER_API
BOOL
WINAPI
EndInputPaneAnimation();

DUSER_API
BOOL
WINAPI
AddLayeredRef(
    _In_ HGADGET Gadget);

DUSER_API
BOOL
WINAPI
ReleaseLayeredRef(
    _In_ HGADGET Gadget);

DUSER_API
BOOL
WINAPI
SetRestoreCachedLayeredRefFlag(
    _In_ HGADGET Gadget);

DUSER_API
BOOL
WINAPI
AdjustClipInsideRef(
    _In_ HGADGET Gadget,
    _In_ BOOL IsAdding);

DUSER_API
BOOL
WINAPI
ClearPushedOpacitiesFromGadgetTree(
    _In_ HGADGET Gadget);

DUSER_API
BOOL
WINAPI
InvalidateLayeredDescendants(
    _In_ HGADGET Gadget);

DUSER_API
BOOL
WINAPI
ClearTopmostVisual(
    _In_opt_ void* Visual);

DUSER_API
BOOL
WINAPI
RemoveClippingImmunityFromVisual(
    _In_ HGADGET Gadget);

DUSER_API
BOOL
WINAPI
GetGadgetVisual(
    _In_ UINT Command,
    _In_ HGADGET Gadget,
    _Outptr_opt_result_maybenull_ void** Visual,
    _Outptr_opt_result_maybenull_ void** ContentVisual,
    _Outptr_opt_result_maybenull_ void** ClipVisual);

DUSER_API
BOOL
WINAPI
DetachGadgetVisuals(
    _In_ UINT Command,
    _In_ HGADGET Gadget,
    _Out_opt_ UINT* VisualCount,
    _Outptr_opt_result_maybenull_ IUnknown** Visual,
    _Outptr_opt_result_maybenull_ IUnknown** ContentVisual,
    _Outptr_opt_result_maybenull_ IUnknown** ClipVisual,
    _Outptr_opt_result_maybenull_ IUnknown** Surface);

DUSER_API
BOOL
WINAPI
DestroyPendingDCVisuals();

DUSER_API
BOOL
WINAPI
ReleaseDetachedObjects(
    _In_ UINT First,
    _In_ UINT Count);

DUSER_API
BOOL
WINAPI
SetWindowResizeFlag(
    _In_ HGADGET Root,
    _In_ BOOL IsResizing);

DUSER_API
BOOL
WINAPI
SetAtlasingHints(
    _In_opt_ SIZE* AtlasSize,
    _In_opt_ RECT* Region0,
    _In_opt_ RECT* Region1,
    _In_opt_ RECT* Region2,
    _In_opt_ RECT* Region3,
    _In_opt_ RECT* Region4);

DUSER_API
BOOL
WINAPI
SetHardwareDeviceUsage(
    _In_ BOOL UseHardware);

DUSER_API
BOOL
WINAPI
SetMinimumDCompVersion(
    _In_ UINT Version);

DUSER_API
BOOL
WINAPI
ResetDUserDevice(
    _In_ HGADGET Gadget);

DUSER_API
BOOL
WINAPI
FreeGdiDxInteropStagingBuffer();

/* Input */

DUSER_API
BOOL
WINAPI
BuildDropTarget(
    _In_ HGADGET Root,
    _In_ HWND Hwnd);

DUSER_API
BOOL
WINAPI
CustomGadgetHitTestQuery(
    _In_ UINT Command,
    _In_ HGADGET Gadget,
    _Inout_ GMSG_QUERYHITTEST* Query);

DUSER_API
BOOL
WINAPI
FindGadgetTargetingInfo(
    _In_ HGADGET Gadget,
    _In_ struct tagTOUCH_HIT_TESTING_INPUT* Input,
    _In_ UINT Flags,
    _Out_ struct tagTOUCH_HIT_TESTING_PROXIMITY_EVALUATION* Evaluation,
    _In_ POINT Adjusted);

/* Debugging */

DUSER_API
void*
__cdecl
AutoTrace(
    _In_z_ _Printf_format_string_ const char* Format,
    ...);

DUSER_API
void*
WINAPI
GetDebug();

#ifdef __cplusplus
}
#endif

/*
 * The original returns Gdiplus::Color by value. The class has constructors, so callers pass a
 * hidden result pointer first; this C signature is the same calling sequence.
 */
EXTERN_C
DUSER_API
Gdiplus::Color*
WINAPI
GetStdColorF(
    _Out_ Gdiplus::Color* Result,
    _In_ UINT Color);

#if defined(__cplusplus) && defined(_GDIPLUSCOLOR_H)
/* The by-value form callers of the original export use */
inline
Gdiplus::Color
GetStdColorF(
    _In_ UINT Color)
{
    Gdiplus::Color Result;

    GetStdColorF(&Result, Color);
    return Result;
}
#endif

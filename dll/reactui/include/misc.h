/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Small helper classes and DUser event structures
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 *              Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#pragma once

namespace DirectUI
{

/* Exported for the int instantiation */
template <typename T>
class UILIB_API SafeArrayAccessor
{
public:
    SafeArrayAccessor();
    ~SafeArrayAccessor();
    SafeArrayAccessor(_In_ const SafeArrayAccessor& Other) = delete;
    SafeArrayAccessor& operator=(_In_ const SafeArrayAccessor& Other) = delete;

    operator T*();
    HRESULT Access(_In_ SAFEARRAY* Array, _In_ VARTYPE ExpectedType);
    int Count();

private:
    void* m_Reserved1;
    void* m_Reserved2;
    void* m_Reserved3;
};

class UILIB_API CritSecLock
{
public:
    CritSecLock(_In_ CRITICAL_SECTION* CriticalSection);
    ~CritSecLock();
    CritSecLock& operator=(_In_ const CritSecLock& Other);
    void Unlock();

private:
    CRITICAL_SECTION* m_CriticalSection;
};

class UILIB_API Expression
{
public:
    Expression() = delete;
    Expression(_In_ const Expression& Other) = delete;
    ~Expression() = delete;

    Expression& operator=(_In_ const Expression& Other);
    void Destroy();
};

class UILIB_API Surface
{
public:
    enum EType
    {
    };

    Surface(_In_ const Surface& Other);
    Surface();
    virtual ~Surface();
    Surface& operator=(_In_ const Surface& Other);

    static enum EType WINAPI GetSurfaceType(_In_ UINT Type);
    static UINT WINAPI GetSurfaceType(_In_ enum EType Type);

    virtual EType GetType() const = 0;
};

class UILIB_API DCSurface : public Surface
{
public:
    DCSurface(_In_ const DCSurface& Other);
    DCSurface(_In_ HDC DeviceContext);
    virtual ~DCSurface();
    DCSurface& operator=(_In_ const DCSurface& Other);

    HDC GetHDC();
    virtual Surface::EType GetType() const;

private:
    HDC m_DeviceContext;
};

enum DUSER_MSG_FLAG : UINT32
{
    GMF_DIRECT = 0x00000000,      /* OnMessage */
    GMF_ROUTED = 0x00000001,      /* PreviewMessage */
    GMF_BUBBLED = 0x00000002,     /* PostMessage */
    GMF_EVENT = 0x00000003,       /* Message turned into an event */
    GMF_DESTINATION = 0x00000003, /* Message reached its target, same as GMF_EVENT */
};

enum DUSER_INPUT_DEVICE : UINT32
{
    GINPUT_MOUSE = 0,
    GINPUT_KEYBOARD = 1,
    GINPUT_JOYSTICK = 2,
};

enum DUSER_INPUT_CODE : UINT32
{
    GMOUSE_MOVE = 0,
    GMOUSE_DOWN = 1,
    GMOUSE_UP = 2,
    GMOUSE_DRAG = 3,
    GMOUSE_HOVER = 4,
    GMOUSE_WHEEL = 5,
    GMOUSE_MAX = 5,

    GBUTTON_NONE = 0,
    GBUTTON_LEFT = 1,
    GBUTTON_RIGHT = 2,
    GBUTTON_MIDDLE = 3,
    GBUTTON_MAX = 3,
};

/* Bit flags */
enum DUSER_INPUT_MODIFIERS : UINT32
{
    GMODIFIER_NONE = 0x00000000,

    GMODIFIER_LCONTROL = 0x00000001,
    GMODIFIER_RCONTROL = 0x00000002,
    GMODIFIER_LSHIFT = 0x00000004,
    GMODIFIER_RSHIFT = 0x00000008,
    GMODIFIER_LALT = 0x00000010,
    GMODIFIER_RALT = 0x00000020,
    GMODIFIER_LBUTTON = 0x00000040,
    GMODIFIER_RBUTTON = 0x00000080,
    GMODIFIER_MBUTTON = 0x00000100,

    GMODIFIER_CONTROL = (GMODIFIER_LCONTROL | GMODIFIER_RCONTROL),
    GMODIFIER_SHIFT = (GMODIFIER_LSHIFT | GMODIFIER_RSHIFT),
    GMODIFIER_ALT = (GMODIFIER_LALT | GMODIFIER_RALT),
};

struct Event
{
    Element* peTarget;
    UID uidType;
    bool fHandled;
    UINT nStage;      /* DUSER_MSG_FLAG */
    bool fUIAHandled;
};

/* Element::Scroll payload */
struct ScrollEvent : Event
{
    int dPos;
};

/* Element::AnimationChange payload */
struct AnimationChangeEvent : Event
{
    bool fStart;
};

/* Button::Click payload */
struct ButtonClickEvent : Event
{
    UINT nCount;
    UINT uModifiers;
    POINT pt;
};

/* Button::Context payload */
struct ButtonContextEvent : Event
{
    UINT uModifiers;
    POINT pt;
};

/* Thumb::Drag payload */
struct ThumbDragEvent : Event
{
    SIZE sizeDelta;
};

struct InputEvent
{
    Element* peTarget;
    bool fHandled;
    UINT nStage;      /* DUSER_MSG_FLAG */
    UINT nDevice;     /* DUSER_INPUT_DEVICE */
    UINT nCode;       /* DUSER_INPUT_CODE */
    UINT uModifiers;  /* DUSER_INPUT_MODIFIERS */
};

/* Payload of GMSG_MOUSE */
struct MouseEvent : InputEvent
{
    POINT ptClientPxl; /* Cursor position in host window client pixels */
    BYTE bButton;      /* GBUTTON_* */
    UINT nFlags;       /* GMOUSE_UP/GMOUSE_DRAG: nonzero when over the gadget that took the press */
};

/* GMOUSE_DRAG payload */
struct MouseDragEvent : MouseEvent
{
    SIZE sizeDelta;
    BOOL fWithin;
};

struct MouseClickEvent : MouseEvent
{
    UINT cClicks;
};

struct MouseWheelEvent : MouseEvent
{
    short sWheel;
};

/*
 * Payload of GMSG_KEYBOARD. GKEY_DOWN and GKEY_UP carry the virtual key in ch,
 * GKEY_CHAR carries the translated character.
 */
struct KeyboardEvent : InputEvent
{
    wchar_t ch;
    unsigned short cRep;
    unsigned short wFlags;
};

/* Element::KeyboardNavigate event */
struct KeyboardNavigateEvent : Event
{
    int iNavDir;
    bool fSetFocus;
};

struct ThemeChangedEvent : Event
{
    WPARAM wParam;
    LPARAM lParam;
};

#define GKEY_DOWN 0
#define GKEY_UP 1
#define GKEY_CHAR 2
#define GKEY_SYSDOWN 3
#define GKEY_SYSUP 4
#define GKEY_SYSCHAR 5

/* Drives a button's pressed and captured state from an input event; true when a click completed */
UILIB_API
bool
WINAPI
CheckClick(
    _In_ InputEvent* Input,
    _Inout_ bool* Pressed,
    _Inout_ bool* Captured);

/* Cached system DPI. DUIXML "rp" units scale by DPI / 96, font points by DPI / 72 */
UILIB_API
int
WINAPI
RosuiGetSystemDPI();

struct RectangleChange
{
};

struct ElementRuntimeId
{
};

class UILIB_API ResourceModuleHandles
{
public:
    ResourceModuleHandles();
    ~ResourceModuleHandles();
    ResourceModuleHandles& operator=(_In_ const ResourceModuleHandles& Other);
    HRESULT GetHandle(_In_z_ LPCWSTR ModuleName, _Out_ HINSTANCE* Instance);

private:
    static volatile LONG g_cRefCount;
};

class DeferCycle
{
};

} // namespace DirectUI

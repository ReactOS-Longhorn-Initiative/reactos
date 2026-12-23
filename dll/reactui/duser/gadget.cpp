/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Gadget creation, host window subclassing and exported gadget APIs
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <d3d11.h>
#include "dcompapi.h"
#include <algorithm>
#include <set>

#define NDEBUG
#include "rosuidebug.h"

/* CreateGadget flags: the low nibble selects the gadget type */
#define ROSUI_GADGET_TYPE_MASK      0xF
#define ROSUI_GADGET_HWND_HOST      1
#define ROSUI_GADGET_NC_HOST        2
#define ROSUI_GADGET_DX_HOST        3
#define ROSUI_GADGET_SIMPLE         5
#define ROSUI_GADGET_MESSAGE        7

/* Drives animations at about 30 fps */
#define ROSUI_ANIMATION_TIMER_ID    1
#define ROSUI_ANIMATION_INTERVAL    33

/* RequestData::DataType asking for the gadget data pointer. TODO: differs on Windows 7 */
#define ROSUI_GETDATA_GADGET_DATA   14

/* Window property holding the GadgetHookData of a host window */
#define ROSUI_HOST_PROPERTY         L"RosuiGadgetHost"

/* DUserPostEvent flags */
#define ROSUI_POST_VALID_MASK       0x3

/* Returned through the enumeration when the callback asks to stop */
#define ROSUI_S_ENUM_STOPPED        ((HRESULT)0x0004000AL)

/* ChangeFocus notification type, same value RootGadget uses */
#define ROSUI_FOCUS_FORCE           3

namespace
{

struct GadgetHookData
{
    WNDPROC OldWndProc;
    RootGadget* Root;
    bool IsContainerDisabled;
};

/** @brief Copy of a message queued by DUserPostEvent or DUserPostMethod. */
struct PostedMessage
{
    std::vector<BYTE> Data;
    UINT Flags;
    bool IsMethod;
};

} // namespace

static IUnknown* s_RenderTarget = NULL;

/* Every live gadget handle, so stale handles can be rejected */
static SRWLOCK s_GadgetLock = SRWLOCK_INIT;
static std::set<Child*> s_Gadgets;
static std::map<DWORD, Child*> s_Tickets;
static DWORD s_NextTicket = 1;

static SRWLOCK s_QueueLock = SRWLOCK_INIT;
static std::list<PostedMessage> s_PostedMessages;

/* Window message that makes a host window deliver the posted gadget messages */
static UINT s_DeliverPostedMsg;

EXTERN_C_START
static VOID DeliverPostedMessages();
EXTERN_C_END

static
VOID
TrackGadget(
    _In_ Child* Gadget)
{
    AcquireSRWLockExclusive(&s_GadgetLock);
    s_Gadgets.insert(Gadget);
    ReleaseSRWLockExclusive(&s_GadgetLock);
}

/** @brief Returns the gadget behind a handle, or NULL if it is not a live gadget. */
static
Child*
LookupGadget(
    _In_opt_ HGADGET Gadget)
{
    Child* Node = (Child*)Gadget;
    bool IsLive;

    if (!Node)
        return NULL;

    AcquireSRWLockShared(&s_GadgetLock);
    IsLive = (s_Gadgets.find(Node) != s_Gadgets.end());
    ReleaseSRWLockShared(&s_GadgetLock);

    return IsLive ? Node : NULL;
}

/** @brief LookupGadget that reports E_INVALIDARG for a bad handle. */
static
Child*
CastGadget(
    _In_opt_ HGADGET Gadget)
{
    Child* Node = LookupGadget(Gadget);

    if (!Node)
        SetLastError(E_INVALIDARG);

    return Node;
}

static
Child*
GetTopOfTree(
    _In_ Child* Gadget)
{
    while (Gadget->m_Parent)
        Gadget = Gadget->m_Parent;

    return Gadget;
}

/** @brief Root the gadget is attached to, NULL for a detached subtree. */
static
RootGadget*
FindRoot(
    _In_ Child* Gadget)
{
    Child* Top = GetTopOfTree(Gadget);

    return Top->m_IsRoot ? (RootGadget*)Top : NULL;
}

static
RootGadget*
CastRoot(
    _In_opt_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return NULL;

    if (!Node->m_IsRoot)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    return (RootGadget*)Node;
}

/** @brief Host client position of a gadget, summed up its parent chain. */
static
POINT
GetGadgetOrigin(
    _In_ Child* Gadget)
{
    POINT Origin = { 0, 0 };

    for (; Gadget; Gadget = Gadget->m_Parent)
    {
        Origin.x += Gadget->m_X;
        Origin.y += Gadget->m_Y;
    }

    return Origin;
}

static
BOOL
HasGadgetProc(
    _In_ Child* Gadget)
{
    return Gadget->m_CreateInfo && Gadget->m_CreateInfo->GadgetProc;
}

static
HRESULT
CallGadgetProc(
    _In_ Child* Gadget,
    _Inout_ GMSG* Message)
{
    return Gadget->m_CreateInfo->GadgetProc((HGADGET)Gadget, Gadget->m_CreateInfo->GadgetData,
                                            (EventMsg*)Message);
}

DUSER_API
HWND
WINAPI
InitGadgets(
    _In_opt_ INITGADGET* Init)
{
    /* TODO: initialize the resource manager and return its message window */
    if (!Init)
        SetLastError(E_INVALIDARG);

    return (HWND)1;
}

static
LRESULT
CALLBACK
GadgetWndproc(
    _In_ HWND Hwnd,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    GadgetHookData* Data = (GadgetHookData*)GetPropW(Hwnd, ROSUI_HOST_PROPERTY);
    WNDPROC OldWndProc;
    RootGadget* Root;

    if (!Data)
        return DefWindowProc(Hwnd, Message, WParam, LParam);

    OldWndProc = Data->OldWndProc;
    Root = Data->Root;

    if (Message == WM_NCDESTROY)
    {
        RemovePropW(Hwnd, ROSUI_HOST_PROPERTY);
        if ((WNDPROC)GetWindowLongPtrW(Hwnd, GWLP_WNDPROC) == GadgetWndproc)
            SetWindowLongPtrW(Hwnd, GWLP_WNDPROC, (LONG_PTR)OldWndProc);

        delete Data;
        return CallWindowProcW(OldWndProc, Hwnd, Message, WParam, LParam);
    }

    /* The root was deleted but a later subclass keeps this procedure in the chain */
    if (!Root)
        return CallWindowProcW(OldWndProc, Hwnd, Message, WParam, LParam);

    if (s_DeliverPostedMsg && Message == s_DeliverPostedMsg)
    {
        DeliverPostedMessages();
        return 0;
    }

    if (Message >= WM_MOUSEFIRST && Message <= WM_MOUSELAST)
    {
        Root->HandleMouse(Message, WParam, LParam);
        return CallWindowProcW(OldWndProc, Hwnd, Message, WParam, LParam);
    }

    switch (Message)
    {
        case WM_PAINT:
            Root->PaintAll(Hwnd);
            break;

        case WM_PRINTCLIENT:
        {
            if (WParam)
            {
                Root->PaintAllToDC(Hwnd, (HDC)WParam);
                return 0;
            }
            break;
        }

        case WM_ERASEBKGND:
            return TRUE;

        case WM_WINDOWPOSCHANGED:
        {
            WINDOWPOS* WindowPos = (WINDOWPOS*)LParam;

            if (!(WindowPos->flags & SWP_NOSIZE))
            {
                RECT ClientRect = {};

                GetClientRect(Hwnd, &ClientRect);
                Root->SetLocation(ClientRect);
            }
            break;
        }

        case WM_MOUSELEAVE:
            Root->HandleMouseLeave();
            break;

        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_CHAR:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_SYSCHAR:
            Root->HandleKeyboard(Message, WParam, LParam);
            break;

        case WM_GETDLGCODE:
            /* Keep arrow, tab and character keys away from dialog navigation */
            return DLGC_WANTALLKEYS | DLGC_WANTARROWS | DLGC_WANTTAB | DLGC_WANTCHARS;

        case WM_TIMER:
        {
            if (WParam != ROSUI_ANIMATION_TIMER_ID)
                break;

            Root->InvalidateAnimating(Hwnd);

            /* Composition hosts never get WM_PAINT, so present pending changes here */
            if (Root->m_UseDComp && Root->m_IsDCompDirty)
                Root->RenderDComp(Hwnd);
            break;
        }
    }

    return CallWindowProcW(OldWndProc, Hwnd, Message, WParam, LParam);
}

static
HRESULT
OverrideWndproc(
    _In_ HWND Hwnd,
    _In_ RootGadget* Gadget)
{
    GadgetHookData* Data = new GadgetHookData();

    Data->OldWndProc = (WNDPROC)GetWindowLongPtrW(Hwnd, GWLP_WNDPROC);
    Data->Root = Gadget;
    Data->IsContainerDisabled = false;

    SetPropW(Hwnd, ROSUI_HOST_PROPERTY, Data);
    SetWindowLongPtrW(Hwnd, GWLP_WNDPROC, (LONG_PTR)&GadgetWndproc);
    return S_OK;
}

static
HRESULT
CreateRootHwndGadget(
    _In_ HWND Hwnd,
    _In_ CREATE_INFO* Info,
    _Outptr_ RootGadget** Result)
{
    RootGadget* Gadget = new RootGadget();
    HWND TopLevel;
    HRESULT hr;

    Gadget->m_CreateInfo = new CREATE_INFO();
    Gadget->m_CreateInfo->GadgetProc = Info->GadgetProc;
    Gadget->m_CreateInfo->GadgetData = Info->GadgetData;
    Gadget->m_Hwnd = Hwnd;

    hr = OverrideWndproc(Hwnd, Gadget);
    if (FAILED(hr))
        return hr;

    /* The timer only invalidates animating gadgets, so it is cheap when idle */
    SetTimer(Hwnd, ROSUI_ANIMATION_TIMER_ID, ROSUI_ANIMATION_INTERVAL, NULL);

    /* Without a redirection bitmap only DirectComposition can show content. Attach
       while the host is still top-level, apps may reparent it afterwards. */
    TopLevel = GetAncestor(Hwnd, GA_ROOT);
    if (TopLevel && (GetWindowLongPtrW(TopLevel, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP))
        Gadget->InitDComp(TopLevel);

    TrackGadget(Gadget);
    *Result = Gadget;
    return S_OK;
}

static
Child*
CreateChildGadget(
    _In_ GADGETPROC GadgetProc,
    _In_opt_ void* GadgetData,
    _In_ bool IsManualPaint)
{
    Child* Gadget = new Child();

    Gadget->m_CreateInfo = new CREATE_INFO();
    Gadget->m_CreateInfo->GadgetProc = GadgetProc;
    Gadget->m_CreateInfo->GadgetData = GadgetData;
    Gadget->m_IsManualPaint = IsManualPaint;

    TrackGadget(Gadget);
    return Gadget;
}

DUSER_API
HGADGET
WINAPI
CreateGadget(
    _In_opt_ HWND Parent,
    _In_ UINT Flags,
    _In_ GADGETPROC GadgetProc,
    _In_opt_ void* GadgetData)
{
    CREATE_INFO Info = { GadgetData, GadgetProc };
    RootGadget* Root = NULL;
    HRESULT hr = S_OK;

    switch (Flags & ROSUI_GADGET_TYPE_MASK)
    {
        case ROSUI_GADGET_HWND_HOST:
        {
            if (!Parent || !IsWindow(Parent))
            {
                SetLastError(E_INVALIDARG);
                return NULL;
            }

            CreateRootHwndGadget(Parent, &Info, &Root);
            return (HGADGET)Root;
        }

        case ROSUI_GADGET_NC_HOST:
        case ROSUI_GADGET_DX_HOST:
            break;

        case ROSUI_GADGET_SIMPLE:
            return (HGADGET)CreateChildGadget(GadgetProc, GadgetData, false);

        case ROSUI_GADGET_MESSAGE:
            return (HGADGET)CreateChildGadget(GadgetProc, GadgetData, true);

        default:
            hr = E_NOTIMPL;
            break;
    }

    SetLastError(hr);
    return NULL;
}

static
VOID
UnlinkGadget(
    _In_ Child* Gadget)
{
    if (!Gadget->m_Parent)
        return;

    Gadget->m_Parent->m_Children.remove(Gadget);
    Gadget->m_Parent = NULL;
}

/* Deletion */

static
VOID
SendDestroyMessage(
    _In_ Child* Gadget,
    _In_ UINT Code)
{
    DestroyMsg Message = {};

    if (!HasGadgetProc(Gadget))
        return;

    Message.Size = sizeof(Message);
    Message.Message = DUSER_DESTROY;
    Message.Gadget = (HGADGET)Gadget;
    Message.Code = Code;
    CallGadgetProc(Gadget, &Message);
}

static
VOID
ReleaseRootResources(
    _In_ RootGadget* Root)
{
    GadgetHookData* Data = NULL;
    HWND Hwnd = Root->m_Hwnd;

    if (Hwnd && IsWindow(Hwnd))
        Data = (GadgetHookData*)GetPropW(Hwnd, ROSUI_HOST_PROPERTY);

    if (Data && Data->Root == Root)
    {
        KillTimer(Hwnd, ROSUI_ANIMATION_TIMER_ID);

        /* Only unhook when nobody subclassed the host after us */
        if ((WNDPROC)GetWindowLongPtrW(Hwnd, GWLP_WNDPROC) == GadgetWndproc)
        {
            SetWindowLongPtrW(Hwnd, GWLP_WNDPROC, (LONG_PTR)Data->OldWndProc);
            RemovePropW(Hwnd, ROSUI_HOST_PROPERTY);
            delete Data;
        }
        else
        {
            Data->Root = NULL;
        }
    }

    if (Root->m_DCompSurface)
        Root->m_DCompSurface->Release();
    if (Root->m_DCompVisual)
        Root->m_DCompVisual->Release();
    if (Root->m_DCompTarget)
        Root->m_DCompTarget->Release();
    if (Root->m_DCompDevice)
        Root->m_DCompDevice->Release();
    if (Root->m_D3DDevice)
        Root->m_D3DDevice->Release();
}

/** @brief Drops every reference to a destroyed gadget and frees it. */
static
VOID
ReleaseGadget(
    _In_ Child* Gadget,
    _In_opt_ RootGadget* Root)
{
    if (Root)
    {
        if (Root->m_Focus == Gadget)
            Root->m_Focus = NULL;
        if (Root->m_MouseOver == Gadget)
            Root->m_MouseOver = NULL;
        if (Root->m_MouseCapture == Gadget)
            Root->m_MouseCapture = NULL;
    }

    if (RootGadget::focused == Gadget)
        RootGadget::focused = NULL;

    for (const GadgetMessageHandler& Entry : Gadget->m_Handlers)
    {
        std::vector<Child*>& Sources = Entry.Handler->m_HandlerSources;

        for (auto Item = Sources.begin(); Item != Sources.end(); ++Item)
        {
            if (*Item == Gadget)
            {
                Sources.erase(Item);
                break;
            }
        }
    }

    for (Child* Source : Gadget->m_HandlerSources)
    {
        std::vector<GadgetMessageHandler>& Handlers = Source->m_Handlers;

        for (auto Item = Handlers.begin(); Item != Handlers.end();)
        {
            if (Item->Handler == Gadget)
                Item = Handlers.erase(Item);
            else
                ++Item;
        }
    }

    AcquireSRWLockExclusive(&s_GadgetLock);
    s_Gadgets.erase(Gadget);
    if (Gadget->m_Ticket)
        s_Tickets.erase(Gadget->m_Ticket);
    ReleaseSRWLockExclusive(&s_GadgetLock);

    delete Gadget->m_CreateInfo;

    if (Gadget->m_IsRoot)
    {
        ReleaseRootResources((RootGadget*)Gadget);
        delete (RootGadget*)Gadget;
        return;
    }

    delete Gadget;
}

/** @brief Destroys a gadget that is already unlinked, children first from the top. */
static
VOID
DestroySubtree(
    _In_ Child* Gadget,
    _In_opt_ RootGadget* Root)
{
    Gadget->m_IsDeleting = true;
    Gadget->m_Style &= ~(GS_VISIBLE | GS_ENABLED);

    while (!Gadget->m_Children.empty())
    {
        Child* Item = Gadget->m_Children.back();

        SendDestroyMessage(Item, ROSUI_DESTROY_START);
        UnlinkGadget(Item);
        DestroySubtree(Item, Root);
    }

    SendDestroyMessage(Gadget, ROSUI_DESTROY_FINAL);
    ReleaseGadget(Gadget, Root);
}

DUSER_API
BOOL
WINAPI
DeleteHandle(
    _In_opt_ HANDLE Handle)
{
    Child* Gadget;
    RootGadget* Root;

    if (RosuiDeleteAction(Handle))
        return TRUE;

    Gadget = CastGadget((HGADGET)Handle);
    if (!Gadget)
        return FALSE;

    if (Gadget->m_IsDeleting)
        return TRUE;

    Gadget->m_IsDeleting = true;
    SendDestroyMessage(Gadget, ROSUI_DESTROY_START);

    /* The proc may have deleted an ancestor, which took this gadget with it */
    if (!LookupGadget((HGADGET)Gadget))
        return TRUE;

    if (Gadget->m_Hwnd)
        InvalidateGadget((HGADGET)Gadget);

    Root = FindRoot(Gadget);
    UnlinkGadget(Gadget);
    DestroySubtree(Gadget, Root);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
IsStartDelete(
    _In_opt_ HANDLE Handle,
    _Out_ BOOL* IsStarted)
{
    Child* Gadget;

    if (!IsStarted)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Gadget = CastGadget((HGADGET)Handle);
    if (!Gadget)
        return FALSE;

    *IsStarted = Gadget->m_IsDeleting ? TRUE : FALSE;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
IsInsideContext(
    _In_opt_ HGADGET Gadget)
{
    Child* Node = LookupGadget(Gadget);

    return (Node && Node->m_ThreadId == GetCurrentThreadId()) ? TRUE : FALSE;
}

/* Messages */

static
VOID
NotifyMessageHandlers(
    _In_ Child* Gadget,
    _Inout_ GMSG* Event)
{
    std::vector<GadgetMessageHandler> Handlers = Gadget->m_Handlers;

    for (const GadgetMessageHandler& Entry : Handlers)
    {
        Child* Handler;

        if (Entry.Message && Entry.Message != Event->Message)
            continue;

        /* An earlier handler may have deleted this one */
        Handler = LookupGadget((HGADGET)Entry.Handler);
        if (!Handler || !HasGadgetProc(Handler))
            continue;

        Handler->m_CreateInfo->GadgetProc((HGADGET)Handler, Handler->m_CreateInfo->GadgetData,
                                          (EventMsg*)Event);
    }
}

EXTERN_C_START

DUSER_API
HRESULT
WINAPI
DUserSendEvent(
    _Inout_ GMSG* Event,
    _In_ UINT Flags)
{
    Child* Gadget = (Child*)Event->Gadget;
    HRESULT Result;

    if (Event->Message == DUSER_GETDATA)
    {
        RequestData* Request = (RequestData*)Event;

        if (Request->DataType == ROSUI_GETDATA_GADGET_DATA)
            Request->Result = Gadget->m_CreateInfo->GadgetData;

        return DUSER_RESULT_HANDLED;
    }

    Result = Gadget->m_CreateInfo->GadgetProc((HGADGET)Gadget, Gadget->m_CreateInfo->GadgetData,
                                              (EventMsg*)Event);

    /* The proc may have deleted the gadget */
    if (LookupGadget((HGADGET)Gadget) && !Gadget->m_Handlers.empty())
        NotifyMessageHandlers(Gadget, Event);

    return Result;
}

DUSER_API
HRESULT
WINAPI
DUserSendMethod(
    _Inout_ MethodMsg* Method)
{
    Child* Gadget;

    if (!Method || Method->Message >= DUSER_EVENT_FIRST)
        return E_INVALIDARG;

    Gadget = LookupGadget(Method->Gadget);
    if (!Gadget || !HasGadgetProc(Gadget))
        return E_INVALIDARG;

    return CallGadgetProc(Gadget, Method);
}

static
HRESULT
QueueMessage(
    _In_ const GMSG* Message,
    _In_ UINT Flags,
    _In_ bool IsMethod)
{
    PostedMessage Entry;
    const BYTE* Bytes = (const BYTE*)Message;
    Child* Target;

    if (Message->Size < sizeof(*Message))
        return E_INVALIDARG;

    Entry.Data.assign(Bytes, Bytes + Message->Size);
    Entry.Flags = Flags;
    Entry.IsMethod = IsMethod;

    AcquireSRWLockExclusive(&s_QueueLock);
    s_PostedMessages.push_back(Entry);
    ReleaseSRWLockExclusive(&s_QueueLock);

    /* The host window drains the queue once the poster returns to its message loop */
    Target = CastGadget(Message->Gadget);
    if (Target && Target->m_Hwnd)
    {
        if (!s_DeliverPostedMsg)
            s_DeliverPostedMsg = RegisterWindowMessageW(L"ReactUI.DeliverPosted");
        if (s_DeliverPostedMsg)
            PostMessageW(Target->m_Hwnd, s_DeliverPostedMsg, 0, 0);
    }
    return S_OK;
}

DUSER_API
HRESULT
WINAPI
DUserPostEvent(
    _In_ const GMSG* Event,
    _In_ UINT Flags)
{
    if (!Event || (Flags & ~ROSUI_POST_VALID_MASK) || Event->Message < DUSER_EVENT_FIRST)
        return E_INVALIDARG;

    if (!LookupGadget(Event->Gadget))
        return E_INVALIDARG;

    return QueueMessage(Event, Flags, false);
}

DUSER_API
HRESULT
WINAPI
DUserPostMethod(
    _In_ const GMSG* Method)
{
    if (!Method || Method->Message >= DUSER_EVENT_FIRST)
        return E_INVALIDARG;

    if (!LookupGadget(Method->Gadget))
        return E_INVALIDARG;

    return QueueMessage(Method, 0, true);
}

/** @brief Delivers everything posted so far; posts made while delivering wait for the next call. */
static
VOID
DeliverPostedMessages()
{
    std::list<PostedMessage> Pending;

    AcquireSRWLockExclusive(&s_QueueLock);
    Pending.swap(s_PostedMessages);
    ReleaseSRWLockExclusive(&s_QueueLock);

    for (PostedMessage& Entry : Pending)
    {
        GMSG* Message = (GMSG*)Entry.Data.data();

        /* The target may have been deleted since the post */
        if (!LookupGadget(Message->Gadget))
            continue;

        if (Entry.IsMethod)
            DUserSendMethod((MethodMsg*)Message);
        else
            DUserSendEvent(Message, Entry.Flags);
    }
}

DUSER_API
BOOL
WINAPI
DUserFlushMessages()
{
    DeliverPostedMessages();
    return FALSE;
}

DUSER_API
BOOL
WINAPI
DUserFlushDeferredMessages()
{
    /* Nothing is ever deferred, posted messages go out through DUserFlushMessages */
    return FALSE;
}

DUSER_API
BOOL
WINAPI
FireGadgetMessages(
    _Inout_updates_(Count) FGM_INFO* Messages,
    _In_ int Count,
    _In_ UINT QueueId)
{
    int i;

    if (Count <= 0 || !Messages)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    /* Validate the whole batch before sending any of it */
    for (i = 0; i < Count; i++)
    {
        GMSG* Message = Messages[i].Message;
        Child* Target;

        if (!Message || (Messages[i].Flags & ~ROSUI_FGM_VALID_MASK) || Message->Size == 0)
        {
            SetLastError(E_INVALIDARG);
            return FALSE;
        }

        Target = LookupGadget(Message->Gadget);
        if (!Target)
        {
            SetLastError(E_INVALIDARG);
            return FALSE;
        }

        Messages[i].Target = (HGADGET)Target;
    }

    for (i = 0; i < Count; i++)
    {
        if (!LookupGadget(Messages[i].Target))
        {
            Messages[i].Result = E_INVALIDARG;
            continue;
        }

        Messages[i].Result = DUserSendEvent(Messages[i].Message, Messages[i].Flags);
    }

    return TRUE;
}

DUSER_API
BOOL
WINAPI
AddGadgetMessageHandler(
    _In_ HGADGET Gadget,
    _In_ MSGID Message,
    _In_ HGADGET Handler)
{
    Child* Source = CastGadget(Gadget);
    Child* Target = CastGadget(Handler);

    if (!Source || !Target)
        return FALSE;

    if (Message < 0)
        return FALSE;

    if (Source->m_IsDeleting || Target->m_IsDeleting)
    {
        SetLastError(ROSUI_E_STARTDESTROY);
        return FALSE;
    }

    for (const GadgetMessageHandler& Entry : Source->m_Handlers)
    {
        if (Entry.Message == Message && Entry.Handler == Target)
            return TRUE;
    }

    Source->m_Handlers.push_back({ Message, Target });
    Target->m_HandlerSources.push_back(Source);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
RemoveGadgetMessageHandler(
    _In_ HGADGET Gadget,
    _In_ MSGID Message,
    _In_ HGADGET Handler)
{
    Child* Source = CastGadget(Gadget);
    Child* Target = CastGadget(Handler);

    if (!Source || !Target)
        return FALSE;

    for (auto Entry = Source->m_Handlers.begin(); Entry != Source->m_Handlers.end(); ++Entry)
    {
        if (Entry->Message != Message || Entry->Handler != Target)
            continue;

        Source->m_Handlers.erase(Entry);

        /* The handler stays a source back-reference while other ids still use it */
        for (const GadgetMessageHandler& Other : Source->m_Handlers)
        {
            if (Other.Handler == Target)
                return TRUE;
        }

        for (auto Item = Target->m_HandlerSources.begin(); Item != Target->m_HandlerSources.end();
             ++Item)
        {
            if (*Item == Source)
            {
                Target->m_HandlerSources.erase(Item);
                break;
            }
        }
        return TRUE;
    }

    SetLastError(E_INVALIDARG);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
ForwardGadgetMessage(
    _In_ HGADGET Root,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    Child* Gadget = CastGadget(Root);
    RootGadget* Host;

    if (!Gadget)
        return FALSE;

    if (!Result)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Result = 0;

    Host = FindRoot(Gadget);
    if (!Host)
        return FALSE;

    if (Message >= WM_MOUSEFIRST && Message <= WM_MOUSELAST)
    {
        switch (Message)
        {
            case WM_MOUSEMOVE:
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
            case WM_LBUTTONDBLCLK:
            case WM_RBUTTONDOWN:
            case WM_RBUTTONUP:
            case WM_RBUTTONDBLCLK:
                Host->HandleMouse(Message, WParam, LParam);
                return TRUE;
        }

        /* Middle button and wheel are not routed through gadgets yet, the window keeps them */
        return FALSE;
    }

    switch (Message)
    {
        case WM_MOUSELEAVE:
            Host->HandleMouseLeave();
            return TRUE;

        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_CHAR:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_SYSCHAR:
            Host->HandleKeyboard(Message, WParam, LParam);
            return TRUE;

        default:
            return FALSE;
    }
}

/* Painting and geometry */

DUSER_API
BOOL
WINAPI
InvalidateGadget(
    _In_ HGADGET Gadget)
{
    Child* Node = (Child*)Gadget;
    RECT GadgetRect;

    if (!Node->m_Hwnd)
        return FALSE;

    /* Composition hosts present from the animation timer instead of WM_PAINT */
    if (Node->m_RootGadget)
        Node->m_RootGadget->m_IsDCompDirty = true;

    /* No background erase, so frequent hover and press invalidations do not flicker */
    GadgetRect = Node->ComputeRect();
    InvalidateRect(Node->m_Hwnd, &GadgetRect, FALSE);
    return TRUE;
}

/** @brief Paints a gadget and its subtree into Hdc, in host client coordinates. */
static
BOOL
PaintSubtree(
    _In_ Child* Gadget,
    _In_ HDC Hdc,
    _In_ const RECT* ClipRect)
{
    RootGadget* Root = FindRoot(Gadget);
    PAINTSTRUCT PaintStruct = {};

    if (!Root)
        return FALSE;

    PaintStruct.hdc = Hdc;
    PaintStruct.rcPaint = *ClipRect;

    if (Gadget == Root)
        Root->PaintTree(Root->m_Hwnd, PaintStruct);
    else
        Gadget->Paint(Root->m_Hwnd, PaintStruct, 0);

    return TRUE;
}

DUSER_API
BOOL
WINAPI
DrawGadgetTree(
    _In_ HGADGET Gadget,
    _In_ HDC Hdc,
    _In_opt_ const RECT* DrawRect,
    _In_ UINT Flags)
{
    Child* Node = CastGadget(Gadget);
    RECT ClipRect;

    if (!Node)
        return FALSE;

    if (!Hdc)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    ClipRect = DrawRect ? *DrawRect : Node->ComputeRect();
    if (!PaintSubtree(Node, Hdc, &ClipRect))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    return TRUE;
}

DUSER_API
BOOL
WINAPI
GetGadgetBitmap(
    _In_ HGADGET Gadget,
    _Outptr_result_maybenull_ HBITMAP* Bitmap,
    _Out_ RECT* BitmapRect)
{
    Child* Node = CastGadget(Gadget);
    BITMAPINFO BitmapInfo = {};
    HBITMAP Snapshot;
    HGDIOBJ OldBitmap;
    RECT GadgetRect;
    void* Bits = NULL;
    HDC MemoryDc;

    if (!Node)
        return FALSE;

    if (!Bitmap || !BitmapRect)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Bitmap = NULL;
    GadgetRect = Node->ComputeRect();
    *BitmapRect = GadgetRect;

    /* A detached gadget has nothing to draw into */
    if (!FindRoot(Node))
        return TRUE;

    BitmapInfo.bmiHeader.biSize = sizeof(BitmapInfo.bmiHeader);
    BitmapInfo.bmiHeader.biWidth = std::max<LONG>(0, GadgetRect.right - GadgetRect.left);
    BitmapInfo.bmiHeader.biHeight = -std::max<LONG>(0, GadgetRect.bottom - GadgetRect.top);
    BitmapInfo.bmiHeader.biPlanes = 1;
    BitmapInfo.bmiHeader.biBitCount = 32;
    BitmapInfo.bmiHeader.biCompression = BI_RGB;

    MemoryDc = CreateCompatibleDC(NULL);
    if (!MemoryDc)
    {
        SetLastError(E_FAIL);
        return FALSE;
    }

    Snapshot = CreateDIBSection(MemoryDc, &BitmapInfo, DIB_RGB_COLORS, &Bits, NULL, 0);
    if (!Snapshot)
    {
        DeleteDC(MemoryDc);
        SetLastError(E_FAIL);
        return FALSE;
    }

    OldBitmap = SelectObject(MemoryDc, Snapshot);
    SetViewportOrgEx(MemoryDc, -GadgetRect.left, -GadgetRect.top, NULL);
    PaintSubtree(Node, MemoryDc, &GadgetRect);
    SelectObject(MemoryDc, OldBitmap);
    DeleteDC(MemoryDc);

    *Bitmap = Snapshot;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetRect(
    _In_ HGADGET Gadget,
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height,
    _In_ UINT Flags)
{
    ((Child*)Gadget)->SetRect(X, Y, Width, Height, Flags);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
GetGadgetRect(
    _In_opt_ HGADGET Gadget,
    _Out_opt_ RECT* Result,
    _In_ UINT Flags)
{
    Child* Node = (Child*)Gadget;

    if (!Result)
        return FALSE;

    if (!Node)
    {
        SetRectEmpty(Result);
        return FALSE;
    }

    *Result = Node->ComputeRect();
    return TRUE;
}

DUSER_API
BOOL
WINAPI
GetGadgetSize(
    _In_ HGADGET Gadget,
    _Out_ SIZE* Size)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (!Size)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Size->cx = Node->m_Width;
    Size->cy = Node->m_Height;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
GetGadgetRgn(
    _In_ HGADGET Gadget,
    _In_ UINT RegionType,
    _In_ HRGN Region,
    _In_ UINT Flags)
{
    RECT GadgetRect = ((Child*)Gadget)->ComputeRect();

    SetRectRgn(Region, GadgetRect.left, GadgetRect.top, GadgetRect.right, GadgetRect.bottom);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
MapGadgetPoints(
    _In_ HGADGET From,
    _In_ HGADGET To,
    _Inout_updates_(Count) POINT* Points,
    _In_ UINT Count)
{
    Child* Source = CastGadget(From);
    Child* Target = CastGadget(To);
    POINT SourceOrigin;
    POINT TargetOrigin;
    UINT i;

    if (!Source || !Target)
        return FALSE;

    if (!Points || GetTopOfTree(Source) != GetTopOfTree(Target))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    SourceOrigin = GetGadgetOrigin(Source);
    TargetOrigin = GetGadgetOrigin(Target);

    for (i = 0; i < Count; i++)
    {
        Points[i].x += SourceOrigin.x - TargetOrigin.x;
        Points[i].y += SourceOrigin.y - TargetOrigin.y;
    }

    return TRUE;
}

DUSER_API
HGADGET
WINAPI
FindGadgetFromPoint(
    _In_ HGADGET Gadget,
    _In_ POINT Point,
    _In_ UINT Style,
    _Out_opt_ POINT* ClientPoint)
{
    Child* Node;
    Child* Hit;

    if (ClientPoint)
    {
        ClientPoint->x = 0;
        ClientPoint->y = 0;
    }

    if (Style & ~ROSUI_GS_VALID_MASK)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    Node = CastGadget(Gadget);
    if (!Node)
        return NULL;

    /* TODO: filter by Style, the hit test only honors visibility */
    Hit = RootGadget::SearchCord(Node, Point.x, Point.y);
    if (Hit && ClientPoint)
    {
        ClientPoint->x = Point.x - Hit->m_ActualX;
        ClientPoint->y = Point.y - Hit->m_ActualY;
    }

    return (HGADGET)Hit;
}

/* Tree */

DUSER_API
BOOL
WINAPI
SetGadgetParent(
    _In_ HGADGET Gadget,
    _In_opt_ HGADGET NewParent,
    _In_opt_ HGADGET Sibling,
    _In_ UINT OrderCommand)
{
    Child* Node = (Child*)Gadget;
    Child* Parent = (Child*)NewParent;

    if (!Node)
        return FALSE;

    /* A NULL parent only detaches, apps do this during teardown */
    if (Node->m_Parent)
    {
        Node->m_Parent->m_Children.remove(Node);
        Node->m_Parent = NULL;
    }

    if (Parent)
    {
        Node->m_Parent = Parent;
        Parent->AddChild(Node);
        Node->RecalculateRect();
    }

    Node->SyncAdaptors(ROSUI_SYNC_PARENT);
    return TRUE;
}

/* The last child in the list paints last, so it is the top of the z order */

DUSER_API
HGADGET
WINAPI
GetGadget(
    _In_ HGADGET Gadget,
    _In_ UINT Command)
{
    Child* Node = CastGadget(Gadget);
    std::list<Child*>::iterator Position;
    std::list<Child*>* Siblings;

    if (!Node)
        return NULL;

    switch (Command)
    {
        case GGET_PARENT:
            return (HGADGET)Node->m_Parent;

        case GGET_NEXT:
        case GGET_PREV:
        {
            if (!Node->m_Parent)
                return NULL;

            Siblings = &Node->m_Parent->m_Children;
            Position = std::find(Siblings->begin(), Siblings->end(), Node);

            /* Next walks down toward the bottom child, previous walks up */
            if (Command == GGET_NEXT)
            {
                if (Position == Siblings->begin())
                    return NULL;
                return (HGADGET)*(--Position);
            }

            ++Position;
            return (Position == Siblings->end()) ? NULL : (HGADGET)*Position;
        }

        case GGET_TOPCHILD:
            return Node->m_Children.empty() ? NULL : (HGADGET)Node->m_Children.back();

        case GGET_BOTTOMCHILD:
            return Node->m_Children.empty() ? NULL : (HGADGET)Node->m_Children.front();

        case GGET_ROOT:
            return (HGADGET)FindRoot(Node);

        default:
            SetLastError(E_INVALIDARG);
            return NULL;
    }
}

DUSER_API
BOOL
WINAPI
SetGadgetOrder(
    _In_ HGADGET Gadget,
    _In_opt_ HGADGET Other,
    _In_ UINT Command)
{
    Child* Node = CastGadget(Gadget);
    std::list<Child*>::iterator Position;
    std::list<Child*>* Siblings;
    Child* Anchor = NULL;

    if (!Node)
        return FALSE;

    if (Command > GORDER_BACKWARD || (Other && !LookupGadget(Other)))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!Node->m_Parent)
        return TRUE;

    Siblings = &Node->m_Parent->m_Children;
    Position = std::find(Siblings->begin(), Siblings->end(), Node);

    /* Forward and backward are a single step past the neighbor above or below */
    if (Command == GORDER_FORWARD)
    {
        std::list<Child*>::iterator Above = Position;

        ++Above;

        Command = GORDER_TOP;
        if (Above != Siblings->end())
        {
            Anchor = *Above;
            Command = GORDER_BEFORE;
        }
    }
    else if (Command == GORDER_BACKWARD)
    {
        Command = GORDER_BOTTOM;
        if (Position != Siblings->begin())
        {
            std::list<Child*>::iterator Below = Position;

            Anchor = *(--Below);
            Command = GORDER_BEHIND;
        }
    }
    else if (Command == GORDER_BEFORE || Command == GORDER_BEHIND)
    {
        Anchor = (Child*)Other;
        if (!Anchor || Anchor == Node || Anchor->m_Parent != Node->m_Parent)
        {
            SetLastError(E_INVALIDARG);
            return FALSE;
        }
    }

    Siblings->erase(Position);

    switch (Command)
    {
        case GORDER_BEFORE:
        {
            std::list<Child*>::iterator After;

            After = std::find(Siblings->begin(), Siblings->end(), Anchor);

            Siblings->insert(++After, Node);
            break;
        }

        case GORDER_BEHIND:
            Siblings->insert(std::find(Siblings->begin(), Siblings->end(), Anchor), Node);
            break;

        case GORDER_BOTTOM:
            Siblings->push_front(Node);
            break;

        default:
            Siblings->push_back(Node);
            break;
    }

    if (Node->m_Hwnd)
        InvalidateGadget((HGADGET)Node);

    return TRUE;
}

static
HRESULT
EnumGadgetTree(
    _In_ Child* Gadget,
    _In_ GADGETENUMPROC EnumProc,
    _In_opt_ void* Data,
    _In_ UINT Flags)
{
    std::vector<Child*> Children;
    UINT ChildFlags;

    if (Flags & ROSUI_GENUM_UNSUPPORTED)
        return E_NOTIMPL;

    if ((Flags & ROSUI_GENUM_CURRENT) && !EnumProc((HGADGET)Gadget, Data))
        return ROSUI_S_ENUM_STOPPED;

    if (!(Flags & (ROSUI_GENUM_SHALLOWCHILDREN | ROSUI_GENUM_CHILDREN |
                   ROSUI_GENUM_DEEPCHILDREN)))
    {
        return S_OK;
    }

    /* Children report themselves; only a deep walk keeps going below them */
    ChildFlags = (Flags & ~(ROSUI_GENUM_SHALLOWCHILDREN | ROSUI_GENUM_CHILDREN)) |
                 ROSUI_GENUM_CURRENT;

    Children.assign(Gadget->m_Children.rbegin(), Gadget->m_Children.rend());
    for (Child* Item : Children)
    {
        HRESULT hr;

        if (!LookupGadget((HGADGET)Item))
            continue;

        hr = EnumGadgetTree(Item, EnumProc, Data, ChildFlags);
        if (hr != S_OK)
            return hr;
    }

    return S_OK;
}

DUSER_API
BOOL
WINAPI
EnumGadgets(
    _In_ HGADGET Gadget,
    _In_ GADGETENUMPROC EnumProc,
    _In_opt_ void* Data,
    _In_ UINT Flags)
{
    Child* Node;
    HRESULT hr;

    if (Flags & ~ROSUI_GENUM_VALID_MASK)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Node = CastGadget(Gadget);
    if (!Node)
        return FALSE;

    if (!EnumProc)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    hr = EnumGadgetTree(Node, EnumProc, Data, Flags);
    if (FAILED(hr))
    {
        SetLastError(hr);
        return FALSE;
    }

    return TRUE;
}

DUSER_API
BOOL
WINAPI
IsGadgetParentChainStyle(
    _In_ HGADGET Gadget,
    _In_ UINT Style,
    _Out_ BOOL* Result,
    _Reserved_ UINT Flags)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (Flags || (Style & ~ROSUI_GS_VALID_MASK) || !Result)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Result = TRUE;
    for (; Node; Node = Node->m_Parent)
    {
        if ((Node->m_Style & Style) != Style)
        {
            *Result = FALSE;
            break;
        }
    }

    return TRUE;
}

/* Style, flags and filters */

DUSER_API
BOOL
WINAPI
SetGadgetStyle(
    _In_ HGADGET Gadget,
    _In_ UINT Style,
    _In_ UINT Mask)
{
    Child* Node = LookupGadget(Gadget);
    UINT OldStyle;

    /* Stored only, painting still follows SetGadgetVisible */
    if (Node)
    {
        OldStyle = Node->m_Style;
        Node->m_Style = (Node->m_Style & ~Mask) | (Style & Mask);
        if (Node->m_Style != OldStyle)
            Node->SyncAdaptors(ROSUI_SYNC_STYLE);
    }

    return TRUE;
}

DUSER_API
UINT
WINAPI
GetGadgetStyle(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return 0;

    return Node->m_Style & ROSUI_GS_VALID_MASK;
}

DUSER_API
BOOL
WINAPI
SetGadgetVisible(
    _In_opt_ HGADGET Gadget,
    _In_ BOOL IsVisible)
{
    Child* Node = (Child*)Gadget;

    if (!Node)
        return FALSE;

    if (Node->m_IsVisible == (IsVisible != FALSE))
    {
        InvalidateGadget(Gadget);
        return TRUE;
    }

    Node->m_IsVisible = (IsVisible != FALSE);
    if (Node->m_IsVisible)
        Node->m_Style |= GS_VISIBLE;
    else
        Node->m_Style &= ~GS_VISIBLE;

    InvalidateGadget(Gadget);
    Node->SyncAdaptors(ROSUI_SYNC_STYLE);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetAnimating(
    _In_ HGADGET Gadget,
    _In_ BOOL IsAnimating)
{
    ((Child*)Gadget)->m_IsAnimating = (IsAnimating != FALSE);
    return TRUE;
}

DUSER_API
UINT
WINAPI
GetGadgetFlags(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return 0;

    return Node->m_Flags;
}

DUSER_API
BOOL
WINAPI
SetGadgetFlags(
    _In_ HGADGET Gadget,
    _In_ UINT Flags,
    _In_ UINT Mask)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if ((Flags & ~ROSUI_GADGET_FLAG_VALID_MASK) || (Mask & ~ROSUI_GADGET_FLAG_VALID_MASK))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Node->m_Flags = (Node->m_Flags & ~Mask) | (Flags & Mask);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetMessageFilter(
    _In_ HGADGET Gadget,
    _In_opt_ void* Cookie,
    _In_ UINT NewFilter,
    _In_ UINT Mask)
{
    Child* Node = (Child*)Gadget;

    Node->m_EventFlags = (Node->m_EventFlags & ~Mask) | (NewFilter & Mask);
    return TRUE;
}

DUSER_API
UINT
WINAPI
GetGadgetMessageFilter(
    _In_ HGADGET Gadget,
    _In_opt_ void* Cookie)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return 0;

    if (Cookie)
    {
        SetLastError(E_INVALIDARG);
        return 0;
    }

    return Node->m_EventFlags;
}

DUSER_API
BOOL
WINAPI
SetGadgetRootInfo(
    _In_ HGADGET Gadget,
    _In_ const ROOT_INFO* Info)
{
    Child* Node = (Child*)Gadget;

    Node->m_RootFlags = (Info->Mask & Info->Options) | (Node->m_RootFlags & ~Info->Options);

    if (Node->m_IsRoot)
    {
        ROOT_INFO* Stored = &((RootGadget*)Node)->m_RootInfo;

        if (Info->Mask & ROSUI_RIM_OPTIONS)
            Stored->Options = Info->Options;
        if (Info->Mask & ROSUI_RIM_SURFACE)
            Stored->Surface = Info->Surface;
        if (Info->Mask & ROSUI_RIM_PALETTE)
            Stored->Palette = Info->Palette;
        if (Info->Mask & ROSUI_RIM_DROPTARGET)
            Stored->DropTarget = Info->DropTarget;
        if (Info->Mask & ROSUI_RIM_MULTITOUCH)
            Stored->MultiTouch = Info->MultiTouch;
        if (Info->Mask & ROSUI_RIM_PRESERVEALPHA)
            Stored->PreserveAlphaChannel = Info->PreserveAlphaChannel;
        if (Info->Mask & ROSUI_RIM_MOUSEINPUTFOCUS)
            Stored->MouseInputFocus = Info->MouseInputFocus;
        if (Info->Mask & ROSUI_RIM_SENDALLPOINTER)
            Stored->SendAllPointerEvents = Info->SendAllPointerEvents;
        if (Info->Mask & ROSUI_RIM_DONOTSTEALFOCUS)
            Stored->DoNotStealFocus = Info->DoNotStealFocus;
    }

    return TRUE;
}

DUSER_API
BOOL
WINAPI
GetGadgetRootInfo(
    _In_ HGADGET Gadget,
    _Inout_ ROOT_INFO* Info)
{
    Child* Node = CastGadget(Gadget);
    const ROOT_INFO* Stored;

    if (!Node || !Node->m_IsRoot)
        return FALSE;

    if (!Info || Info->Size != sizeof(*Info) || (Info->Mask & ~ROSUI_RIM_VALID_MASK))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Stored = &((RootGadget*)Node)->m_RootInfo;
    if (Info->Mask & ROSUI_RIM_OPTIONS)
        Info->Options = Stored->Options;
    if (Info->Mask & ROSUI_RIM_SURFACE)
        Info->Surface = Stored->Surface;
    if (Info->Mask & ROSUI_RIM_PALETTE)
        Info->Palette = Stored->Palette;
    if (Info->Mask & ROSUI_RIM_DROPTARGET)
        Info->DropTarget = Stored->DropTarget;
    if (Info->Mask & ROSUI_RIM_MULTITOUCH)
        Info->MultiTouch = Stored->MultiTouch;
    if (Info->Mask & ROSUI_RIM_PRESERVEALPHA)
        Info->PreserveAlphaChannel = Stored->PreserveAlphaChannel;
    if (Info->Mask & ROSUI_RIM_MOUSEINPUTFOCUS)
        Info->MouseInputFocus = Stored->MouseInputFocus;
    if (Info->Mask & ROSUI_RIM_SENDALLPOINTER)
        Info->SendAllPointerEvents = Stored->SendAllPointerEvents;
    if (Info->Mask & ROSUI_RIM_DONOTSTEALFOCUS)
        Info->DoNotStealFocus = Stored->DoNotStealFocus;

    return TRUE;
}

/* Transform and fill */

DUSER_API
BOOL
WINAPI
GetGadgetRotation(
    _In_ HGADGET Gadget,
    _Out_ float* Angle)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (!Angle)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Angle = Node->m_Rotation;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetRotation(
    _In_ HGADGET Gadget,
    _In_ float Angle)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    /* Roots cannot be rotated */
    if (Node->m_IsRoot)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (Node->m_Rotation != Angle)
    {
        Node->m_Rotation = Angle;
        if (Node->m_Hwnd)
            InvalidateGadget(Gadget);
    }

    return TRUE;
}

DUSER_API
BOOL
WINAPI
GetGadgetScale(
    _In_ HGADGET Gadget,
    _Out_ float* ScaleX,
    _Out_ float* ScaleY)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (!ScaleX || !ScaleY)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *ScaleX = Node->m_ScaleX;
    *ScaleY = Node->m_ScaleY;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetScale(
    _In_ HGADGET Gadget,
    _In_ float ScaleX,
    _In_ float ScaleY)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (ScaleX <= 0.0f || ScaleY <= 0.0f)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (Node->m_ScaleX != ScaleX || Node->m_ScaleY != ScaleY)
    {
        Node->m_ScaleX = ScaleX;
        Node->m_ScaleY = ScaleY;
        if (Node->m_Hwnd)
            InvalidateGadget(Gadget);
    }

    return TRUE;
}

DUSER_API
BOOL
WINAPI
GetGadgetCenterPoint(
    _In_ HGADGET Gadget,
    _Out_ float* CenterX,
    _Out_ float* CenterY)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (!CenterX || !CenterY)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *CenterX = Node->m_CenterX;
    *CenterY = Node->m_CenterY;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetCenterPoint(
    _In_ HGADGET Gadget,
    _In_ float CenterX,
    _In_ float CenterY)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (Node->m_CenterX != CenterX || Node->m_CenterY != CenterY)
    {
        Node->m_CenterX = CenterX;
        Node->m_CenterY = CenterY;
        if (Node->m_Hwnd)
            InvalidateGadget(Gadget);
    }

    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetFillI(
    _In_ HGADGET Gadget,
    _In_opt_ HBRUSH Brush,
    _In_ BYTE Alpha,
    _In_ int BrushWidth,
    _In_ int BrushHeight)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    /* The caller keeps owning the brush, a NULL brush removes the fill */
    Node->m_FillBrushF = NULL;
    Node->m_FillBrush = Brush;
    Node->m_FillAlpha = Alpha;
    Node->m_FillWidth = BrushWidth;
    Node->m_FillHeight = BrushHeight;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetFillF(
    _In_ HGADGET Gadget,
    _In_opt_ Gdiplus::Brush* Brush)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    Node->m_FillBrush = NULL;
    Node->m_FillBrushF = Brush;
    return TRUE;
}

/* Buffer, layer and composition state */

DUSER_API
BOOL
WINAPI
GetGadgetBufferInfo(
    _In_ HGADGET Gadget,
    _Inout_ BUFFER_INFO* Info)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (!Info || Info->Size != sizeof(*Info) || (Info->Mask & ~ROSUI_BIM_VALID_MASK))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!(Node->m_Style & GS_BUFFERED))
    {
        SetLastError(ROSUI_E_NOTBUFFERED);
        return FALSE;
    }

    /* Every field is returned regardless of the requested mask */
    Info->Mask = ROSUI_BIM_VALID_MASK;
    Info->Style = Node->m_BufferInfo.Style;
    Info->Alpha = Node->m_BufferInfo.Alpha;
    Info->Fill = Node->m_BufferInfo.Fill;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetBufferInfo(
    _In_ HGADGET Gadget,
    _In_ const BUFFER_INFO* Info)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (!Info || Info->Size != sizeof(*Info) || (Info->Mask & ~ROSUI_BIM_VALID_MASK))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!(Node->m_Style & GS_BUFFERED))
    {
        SetLastError(ROSUI_E_NOTBUFFERED);
        return FALSE;
    }

    Node->m_BufferInfo.Mask |= Info->Mask;
    if (Info->Mask & ROSUI_BIM_STYLE)
        Node->m_BufferInfo.Style = Info->Style;
    if (Info->Mask & ROSUI_BIM_ALPHA)
        Node->m_BufferInfo.Alpha = Info->Alpha;
    if (Info->Mask & ROSUI_BIM_FILL)
        Node->m_BufferInfo.Fill = Info->Fill;

    return TRUE;
}

static
VOID
CopyLayerInfo(
    _Out_ LAYER_INFO* Target,
    _In_ const LAYER_INFO* Source,
    _In_ UINT Mask)
{
    if (Mask & ROSUI_LIM_VISUAL)
    {
        Target->VisualProperty0 = Source->VisualProperty0;
        Target->VisualProperty1 = Source->VisualProperty1;
    }
    if (Mask & ROSUI_LIM_ZORDER)
        Target->ZOrder = Source->ZOrder;
    if (Mask & ROSUI_LIM_CONTENT)
        Target->Content = Source->Content;
    if (Mask & ROSUI_LIM_CONTENTFLAG)
        Target->ContentFlag = Source->ContentFlag;
    if (Mask & ROSUI_LIM_PERSPECTIVE)
    {
        Target->PerspectiveX = Source->PerspectiveX;
        Target->PerspectiveY = Source->PerspectiveY;
        Target->IsPerspectiveRelative = Source->IsPerspectiveRelative;
    }
    if (Mask & ROSUI_LIM_PERSPECTIVEDEGREE)
    {
        Target->PerspectiveDegree = Source->PerspectiveDegree;
        Target->IsPerspectiveRelative = Source->IsPerspectiveRelative;
    }
    if (Mask & ROSUI_LIM_DEPTH)
        Target->Depth = Source->Depth;
    if (Mask & ROSUI_LIM_HARDWARE)
        Target->IsHardware = Source->IsHardware;
}

DUSER_API
BOOL
WINAPI
GetGadgetLayerInfo(
    _In_ HGADGET Gadget,
    _Inout_ LAYER_INFO* Info)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (!Info || Info->Size != sizeof(*Info) || (Info->Mask & ~ROSUI_LIM_VALID_MASK))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!(Node->m_Style & ROSUI_GS_LAYERED))
    {
        SetLastError(ROSUI_E_NOTLAYERED);
        return FALSE;
    }

    CopyLayerInfo(Info, &Node->m_LayerInfo, Info->Mask);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetLayerInfo(
    _In_ HGADGET Gadget,
    _In_ const LAYER_INFO* Info)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (!Info || Info->Size != sizeof(*Info) || (Info->Mask & ~ROSUI_LIM_VALID_MASK))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!(Node->m_Style & ROSUI_GS_LAYERED))
    {
        SetLastError(ROSUI_E_NOTLAYERED);
        return FALSE;
    }

    CopyLayerInfo(&Node->m_LayerInfo, Info, Info->Mask);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
AddLayeredRef(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    Node->m_LayeredRefCount++;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
ReleaseLayeredRef(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (Node->m_LayeredRefCount <= 0)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Node->m_LayeredRefCount--;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetRestoreCachedLayeredRefFlag(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);

    /* The reference reports FALSE even when the flag was set */
    if (Node)
        Node->m_IsRestoreCachedLayeredRef = true;

    return FALSE;
}

DUSER_API
BOOL
WINAPI
AdjustClipInsideRef(
    _In_ HGADGET Gadget,
    _In_ BOOL IsAdding)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    if (IsAdding)
    {
        Node->m_ClipInsideRefCount++;
        return TRUE;
    }

    if (Node->m_ClipInsideRefCount <= 0)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Node->m_ClipInsideRefCount--;
    return TRUE;
}

static
VOID
ClearPushedOpacity(
    _In_ Child* Gadget)
{
    Gadget->m_Flags &= ~ROSUI_GADGET_FLAG_PUSHED_OPACITY;

    for (Child* Item : Gadget->m_Children)
        ClearPushedOpacity(Item);
}

DUSER_API
BOOL
WINAPI
ClearPushedOpacitiesFromGadgetTree(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    ClearPushedOpacity(Node);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
InvalidateLayeredDescendants(
    _In_ HGADGET Gadget)
{
    /* Gadgets are never composited as separate layers, so there is nothing to refresh */
    return CastGadget(Gadget) ? TRUE : FALSE;
}

DUSER_API
BOOL
WINAPI
SetWindowResizeFlag(
    _In_ HGADGET Root,
    _In_ BOOL IsResizing)
{
    Child* Node = CastGadget(Root);

    /* The reference reports FALSE even when the flag was stored */
    if (Node && Node->m_IsRoot)
        ((RootGadget*)Node)->m_IsResizing = (IsResizing != FALSE);

    return FALSE;
}

DUSER_API
BOOL
WINAPI
ResetDUserDevice(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);
    RootGadget* Root;

    if (!Node)
        return FALSE;

    /* The composition surface is recreated lazily, so a reset is a full repaint */
    Root = FindRoot(Node);
    if (Root)
    {
        Root->m_IsDCompDirty = true;
        if (Root->m_Hwnd)
            InvalidateRect(Root->m_Hwnd, NULL, FALSE);
    }

    return TRUE;
}

DUSER_API
BOOL
WINAPI
GadgetTransCompositionChanged(
    _In_ HGADGET Root)
{
    /* No transition visuals exist that would need rebuilding */
    return CastRoot(Root) ? TRUE : FALSE;
}

DUSER_API
BOOL
WINAPI
GetFinalAnimatingPosition(
    _In_ HGADGET Gadget,
    _Out_ POINT* Position,
    _In_ bool IsClientRelative)
{
    Child* Node;

    if (!Position)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Position->x = 0;
    Position->y = 0;

    Node = CastGadget(Gadget);
    if (!Node)
        return FALSE;

    /* Nothing animates positions, so the final position is the current one */
    Position->x = Node->m_X;
    Position->y = Node->m_Y;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
DisableContainerHwnd(
    _In_ HWND Hwnd)
{
    GadgetHookData* Data;

    if (!IsWindow(Hwnd))
        return FALSE;

    Data = (GadgetHookData*)GetPropW(Hwnd, ROSUI_HOST_PROPERTY);
    if (!Data)
        return FALSE;

    Data->IsContainerDisabled = true;
    return TRUE;
}

/* Focus and capture */

DUSER_API
BOOL
WINAPI
SetGadgetFocus(
    _In_opt_ HGADGET Gadget)
{
    Child* Node = (Child*)Gadget;

    if (!Node || !Node->m_RootGadget)
        return FALSE;

    Node->m_RootGadget->ChangeFocus(Node);
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetFocusEx(
    _In_opt_ HGADGET Gadget,
    _In_ UINT Command)
{
    return SetGadgetFocus(Gadget);
}

DUSER_API
HGADGET
WINAPI
GetGadgetFocus()
{
    HWND FocusWindow = GetFocus();
    Child* Result = NULL;

    /* The root hosted in the focused window wins, otherwise the last focus anywhere */
    if (FocusWindow)
    {
        GadgetHookData* Data = (GadgetHookData*)GetPropW(FocusWindow, ROSUI_HOST_PROPERTY);

        if (Data && Data->Root)
            Result = Data->Root->m_Focus;
    }

    if (!Result)
        Result = RootGadget::focused;

    return (HGADGET)Result;
}

DUSER_API
BOOL
WINAPI
ReleaseMouseCapture(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);
    RootGadget* Root;

    if (!Node)
        return FALSE;

    Root = FindRoot(Node);
    if (!Root)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    Root->m_MouseCapture = NULL;
    if (Root->m_Hwnd && GetCapture() == Root->m_Hwnd)
        ReleaseCapture();

    return TRUE;
}

/* Tickets */

DUSER_API
DWORD
WINAPI
GetGadgetTicket(
    _In_ HGADGET Gadget)
{
    Child* Node = CastGadget(Gadget);
    DWORD Ticket;

    if (!Node)
        return 0;

    AcquireSRWLockExclusive(&s_GadgetLock);
    if (!Node->m_Ticket)
    {
        /* Skip zero and tickets still in use after the counter wraps */
        do
        {
            Ticket = s_NextTicket++;
        } while (!Ticket || s_Tickets.find(Ticket) != s_Tickets.end());

        Node->m_Ticket = Ticket;
        s_Tickets[Ticket] = Node;
    }
    Ticket = Node->m_Ticket;
    ReleaseSRWLockExclusive(&s_GadgetLock);

    return Ticket;
}

DUSER_API
HGADGET
WINAPI
LookupGadgetTicket(
    _In_ DWORD Ticket)
{
    Child* Result = NULL;

    AcquireSRWLockShared(&s_GadgetLock);
    auto Entry = s_Tickets.find(Ticket);
    if (Entry != s_Tickets.end())
        Result = Entry->second;
    ReleaseSRWLockShared(&s_GadgetLock);

    return (HGADGET)Result;
}

/* Properties */

DUSER_API
BOOL
WINAPI
GetGadgetProperty(
    _In_ HGADGET Gadget,
    _In_ PRID Property,
    _Outptr_result_maybenull_ void** Value)
{
    Child* Node;

    if (!Value)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Value = NULL;

    Node = CastGadget(Gadget);
    if (!Node)
        return FALSE;

    auto Entry = Node->m_Properties.find(Property);
    if (Entry == Node->m_Properties.end())
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Value = Entry->second;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetGadgetProperty(
    _In_ HGADGET Gadget,
    _In_ PRID Property,
    _In_opt_ void* Value)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    Node->m_Properties[Property] = Value;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
RemoveGadgetProperty(
    _In_ HGADGET Gadget,
    _In_ PRID Property)
{
    Child* Node = CastGadget(Gadget);

    if (!Node)
        return FALSE;

    Node->m_Properties.erase(Property);
    return TRUE;
}

/* DirectWrite render target cache */

DUSER_API
BOOL
WINAPI
CacheDWriteRenderTarget(
    _In_opt_ IUnknown* RenderTarget)
{
    if (RenderTarget)
        RenderTarget->AddRef();

    if (s_RenderTarget)
        s_RenderTarget->Release();

    s_RenderTarget = RenderTarget;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
GetCachedDWriteRenderTarget(
    _In_ REFIID InterfaceId,
    _Outptr_result_maybenull_ void** RenderTarget)
{
    HRESULT hr = S_OK;

    *RenderTarget = NULL;
    if (s_RenderTarget)
        hr = s_RenderTarget->QueryInterface(InterfaceId, RenderTarget);

    return SUCCEEDED(hr);
}

EXTERN_C_END

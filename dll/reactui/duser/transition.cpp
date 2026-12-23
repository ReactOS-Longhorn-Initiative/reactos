/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Actions, animations, transitions and composition device settings
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <algorithm>
#include <set>

#define NDEBUG
#include "rosuidebug.h"

/* No transition engine exists, so the transition APIs report its absence like the
   reference does when the transition context was never created */

static DWORD s_ActionTimeslice = 0;
static BOOL s_UseHardwareDevice = FALSE;
static UINT s_MinimumDCompVersion = 0;

/* Durations and delays below this many seconds count as now */
static const float ROSUI_ACTION_PRESENT_TIME = 0.01f;

/* Pause between callbacks when GMA_ACTION::dwPause is 0; (DWORD)-1 asks for no pause */
static const DWORD ROSUI_ACTION_DEFAULT_PAUSE = 33;

/* Shortest wait between two scheduler passes while an action is running */
static const DWORD ROSUI_ACTION_MIN_WAIT = 5;

/* An action made by CreateAction. The handle holds one reference, the scheduler list another. */
struct RosuiAction
{
    GMA_ACTION Desc;
    DWORD ThreadId;
    DWORD StartTick;
    DWORD LastFireTick;
    float Progress;
    int EventCount;
    LONG RefCount;
    bool IsPresent;
    bool IsInstant;
    bool IsListed;
    bool IsDone;
    bool IsFinished;
    bool IsHandleDropped;
};

/* Actions of one thread: running ones and ones waiting for their delay */
struct RosuiActionThread
{
    std::vector<RosuiAction*> Present;
    std::vector<RosuiAction*> Future;
    UINT_PTR TimerId;
};

static SRWLOCK s_ActionLock = SRWLOCK_INIT;
static std::map<DWORD, RosuiActionThread> s_ActionThreads;
static std::set<RosuiAction*> s_Actions;

static
bool
IsPresentTime(
    _In_ float Seconds)
{
    return Seconds < ROSUI_ACTION_PRESENT_TIME;
}

/* Gap between the end of one period and the start of the next */
static
float
GetStartDelay(
    _In_ const RosuiAction* Action)
{
    float Delay = Action->Desc.flPeriod - Action->Desc.flDuration;

    return (Delay >= 0.0f) ? Delay : 0.0f;
}

static
void
ResetFuture(
    _Inout_ RosuiAction* Action,
    _In_ DWORD Now,
    _In_ bool IsFirstPeriod)
{
    float Delay = IsFirstPeriod ? Action->Desc.flDelay : GetStartDelay(Action);

    Action->StartTick = Now + (int)(Delay * 1000.0f);
}

static
void
SetPresent(
    _Inout_ RosuiAction* Action,
    _In_ bool IsPresent)
{
    Action->IsPresent = IsPresent;
    if (IsPresent)
        Action->Desc.flDelay = 0.0f;
}

static
bool
RemoveFromList(
    _Inout_ std::vector<RosuiAction*>& List,
    _In_ RosuiAction* Action)
{
    auto Found = std::find(List.begin(), List.end(), Action);

    if (Found == List.end())
        return false;

    List.erase(Found);
    return true;
}

static void FireFinal(_Inout_ RosuiAction* Action);
static void DropHandle(_Inout_ RosuiAction* Action);

/* Returns false once the last reference is gone and the action was freed */
static
bool
ReleaseAction(
    _Inout_ RosuiAction* Action)
{
    if (InterlockedDecrement(&Action->RefCount))
        return true;

    AcquireSRWLockExclusive(&s_ActionLock);
    s_Actions.erase(Action);
    ReleaseSRWLockExclusive(&s_ActionLock);

    FireFinal(Action);
    delete Action;
    return false;
}

static
void
FireAction(
    _Inout_ RosuiAction* Action)
{
    GMA_ACTIONINFO Info = {};

    Info.hact = (HACTION)Action;
    Info.pvData = Action->Desc.pvData;
    Info.flDuration = Action->Desc.flDuration;
    Info.flProgress = Action->Progress;
    Info.cEvent = Action->EventCount;
    Info.fFinished = Action->IsFinished;
    Action->EventCount += 1;

    if (Action->Desc.pfnProc)
        Action->Desc.pfnProc(&Info);

    /* The last period is over, so the handle goes away on its own */
    if (!Action->IsFinished && Action->IsDone)
        DropHandle(Action);
}

/* Last callback, with fFinished set; nothing is called for the action after it */
static
void
FireFinal(
    _Inout_ RosuiAction* Action)
{
    if (Action->IsFinished)
        return;

    Action->Progress = 1.0f;
    Action->IsFinished = true;
    FireAction(Action);
    Action->Desc.pfnProc = NULL;
}

static
void
DropHandle(
    _Inout_ RosuiAction* Action)
{
    bool WasListed = false;

    if (Action->IsFinished || Action->IsHandleDropped)
        return;

    Action->IsHandleDropped = true;

    AcquireSRWLockExclusive(&s_ActionLock);
    if (Action->IsListed)
    {
        auto Found = s_ActionThreads.find(Action->ThreadId);

        if (Found != s_ActionThreads.end() && !RemoveFromList(Found->second.Present, Action))
            RemoveFromList(Found->second.Future, Action);
        Action->IsListed = false;
        WasListed = true;
    }
    ReleaseSRWLockExclusive(&s_ActionLock);

    if (WasListed)
        ReleaseAction(Action);

    if (ReleaseAction(Action))
        FireFinal(Action);
}

/* Milliseconds until this thread's scheduler should run again, INFINITE when idle */
static
DWORD
GetNextWait(
    _In_ const RosuiActionThread& Thread,
    _In_ DWORD Now)
{
    DWORD Wait = INFINITE;

    if (!Thread.Present.empty())
    {
        for (RosuiAction* Action : Thread.Present)
        {
            if (Action->Desc.dwPause < Wait)
                Wait = Action->Desc.dwPause;
            if (!Wait)
                break;
        }
        return Wait;
    }

    for (RosuiAction* Action : Thread.Future)
    {
        int Remaining = (int)(Action->StartTick - Now);
        DWORD Due = (Remaining > 0) ? (DWORD)Remaining : 0;

        if (Due < Wait)
            Wait = Due;
    }
    return Wait;
}

/* Runs one pass over the actions of the calling thread and calls the ones that are due */
static
void
ProcessThreadActions(VOID)
{
    DWORD ThreadId = GetCurrentThreadId();
    DWORD Now = GetTickCount();
    std::vector<RosuiAction*> ToFire;
    std::vector<RosuiAction*> ToDrop;

    AcquireSRWLockExclusive(&s_ActionLock);
    RosuiActionThread& Thread = s_ActionThreads[ThreadId];

    /* Delayed actions whose time has come start their first period */
    std::vector<RosuiAction*> Waiting = Thread.Future;
    for (RosuiAction* Action : Waiting)
    {
        if ((int)(Now - Action->StartTick) < 0)
            continue;

        RemoveFromList(Thread.Future, Action);
        SetPresent(Action, true);
        Action->StartTick = Now;
        Thread.Present.push_back(Action);
    }

    std::vector<RosuiAction*> Running = Thread.Present;
    for (RosuiAction* Action : Running)
    {
        bool IsPeriodOver = false;
        bool IsFireDue = false;

        if (!Action->IsPresent)
        {
            IsPeriodOver = ((int)(Now - Action->StartTick) >= 0);
        }
        else if (Action->IsInstant)
        {
            Action->Progress = 1.0f;
            Action->LastFireTick = Now;
            IsPeriodOver = true;
            IsFireDue = true;
        }
        else
        {
            float Elapsed = (float)(int)(Now - Action->StartTick);
            float Progress = Elapsed / Action->Desc.flDuration / 1000.0f;

            if (Progress > 1.0f)
                Progress = 1.0f;

            if ((int)(Now - Action->Desc.dwPause - Action->LastFireTick) > 0)
            {
                IsFireDue = true;
                Action->LastFireTick = Now;
            }

            if (Progress >= 1.0f)
            {
                IsPeriodOver = true;
                IsFireDue = true;
            }
            Action->Progress = Progress;
        }

        if (IsFireDue)
        {
            InterlockedIncrement(&Action->RefCount);
            ToFire.push_back(Action);
        }

        if (!IsPeriodOver)
            continue;

        RemoveFromList(Thread.Present, Action);
        Action->IsListed = false;

        if (Action->Desc.cRepeat && Action->Desc.cRepeat != (UINT)-1)
            Action->Desc.cRepeat -= 1;

        if (Action->Desc.cRepeat)
        {
            bool IsNextPresent = IsPresentTime(GetStartDelay(Action));

            if (IsNextPresent)
                Action->StartTick = Now;
            else
                ResetFuture(Action, Now, false);

            SetPresent(Action, IsNextPresent);
            if (IsNextPresent)
                Thread.Present.push_back(Action);
            else
                Thread.Future.push_back(Action);
            Action->IsListed = true;
        }
        else
        {
            Action->IsDone = true;
            ToDrop.push_back(Action);
        }
    }
    ReleaseSRWLockExclusive(&s_ActionLock);

    /* The scheduler's reference on actions that ran their last period */
    for (RosuiAction* Action : ToDrop)
        ReleaseAction(Action);

    for (RosuiAction* Action : ToFire)
    {
        FireAction(Action);
        ReleaseAction(Action);
    }
}

static VOID CALLBACK ActionTimerProc(_In_ HWND Hwnd, _In_ UINT Message, _In_ UINT_PTR TimerId,
                                     _In_ DWORD Time);

/* Arms or stops the calling thread's timer so the scheduler runs when the next action is due */
static
void
ScheduleThreadActions(VOID)
{
    DWORD ThreadId = GetCurrentThreadId();
    DWORD Wait;
    UINT_PTR OldTimer;

    AcquireSRWLockExclusive(&s_ActionLock);
    RosuiActionThread& Thread = s_ActionThreads[ThreadId];
    Wait = GetNextWait(Thread, GetTickCount());
    OldTimer = Thread.TimerId;
    Thread.TimerId = 0;
    if (Wait == INFINITE)
        s_ActionThreads.erase(ThreadId);
    ReleaseSRWLockExclusive(&s_ActionLock);

    if (OldTimer)
        KillTimer(NULL, OldTimer);

    if (Wait == INFINITE)
        return;

    if (Wait < ROSUI_ACTION_MIN_WAIT)
        Wait = ROSUI_ACTION_MIN_WAIT;
    if (Wait < s_ActionTimeslice)
        Wait = s_ActionTimeslice;

    UINT_PTR NewTimer = SetTimer(NULL, 0, Wait, ActionTimerProc);

    AcquireSRWLockExclusive(&s_ActionLock);
    s_ActionThreads[ThreadId].TimerId = NewTimer;
    ReleaseSRWLockExclusive(&s_ActionLock);
}

static
VOID
CALLBACK
ActionTimerProc(
    _In_ HWND Hwnd,
    _In_ UINT Message,
    _In_ UINT_PTR TimerId,
    _In_ DWORD Time)
{
    ProcessThreadActions();
    ScheduleThreadActions();
}

/* DeleteHandle for actions; FALSE when Handle is not a live action */
BOOL
RosuiDeleteAction(
    _In_opt_ HANDLE Handle)
{
    RosuiAction* Action = (RosuiAction*)Handle;
    bool IsAction;

    AcquireSRWLockShared(&s_ActionLock);
    IsAction = Action && s_Actions.find(Action) != s_Actions.end();
    ReleaseSRWLockShared(&s_ActionLock);

    if (!IsAction)
        return FALSE;

    if (Action->IsFinished || Action->IsHandleDropped)
        return FALSE;

    DWORD ThreadId = Action->ThreadId;
    DropHandle(Action);

    if (ThreadId == GetCurrentThreadId())
        ScheduleThreadActions();
    return TRUE;
}

/* Callbacks run on the creating thread from its message loop, through a thread timer */
DUSER_API
HACTION
WINAPI
CreateAction(
    _In_ const GMA_ACTION* Desc)
{
    RosuiAction* Action;
    DWORD Now;
    bool IsPresent;

    if (!Desc || Desc->cbSize != sizeof(*Desc))
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    Action = new RosuiAction();
    Action->Desc = *Desc;
    Action->ThreadId = GetCurrentThreadId();
    Action->RefCount = 2;

    if (Action->Desc.dwPause == 0)
        Action->Desc.dwPause = ROSUI_ACTION_DEFAULT_PAUSE;
    else if (Action->Desc.dwPause == (DWORD)-1)
        Action->Desc.dwPause = 0;

    Now = GetTickCount();
    IsPresent = IsPresentTime(Desc->flDelay);
    Action->IsInstant = IsPresentTime(Desc->flDuration);
    Action->LastFireTick = Now;
    if (IsPresent)
        Action->StartTick = Now;
    else
        ResetFuture(Action, Now, true);
    SetPresent(Action, IsPresent);

    AcquireSRWLockExclusive(&s_ActionLock);
    RosuiActionThread& Thread = s_ActionThreads[Action->ThreadId];
    if (IsPresent)
        Thread.Present.push_back(Action);
    else
        Thread.Future.push_back(Action);
    Action->IsListed = true;
    s_Actions.insert(Action);
    ReleaseSRWLockExclusive(&s_ActionLock);

    ScheduleThreadActions();
    return (HACTION)Action;
}

DUSER_API
BOOL
WINAPI
GetActionTimeslice(
    _Out_ DWORD* Timeslice)
{
    if (!Timeslice)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Timeslice = s_ActionTimeslice;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetActionTimeslice(
    _In_ DWORD Timeslice)
{
    s_ActionTimeslice = Timeslice;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
BuildAnimation(
    _In_ UINT AnimationId,
    _In_ int Version,
    _In_ GANI_DESC* Desc,
    _In_ REFIID InterfaceId,
    _Outptr_result_maybenull_ void** Animation)
{
    if (Version || !Animation)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Animation = NULL;
    DPRINT1("Animation %u is not implemented\n", AnimationId);
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
BuildInterpolation(
    _In_ UINT InterpolationId,
    _In_ int Version,
    _In_ REFIID InterfaceId,
    _Outptr_result_maybenull_ void** Interpolation)
{
    if (Version || !Interpolation)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Interpolation = NULL;
    DPRINT1("Interpolation %u is not implemented\n", InterpolationId);
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
GetGadgetAnimation(
    _In_ HGADGET Gadget,
    _In_ int AnimationId,
    _In_ REFIID InterfaceId,
    _Outptr_result_maybenull_ void** Animation)
{
    if (!Gadget || !Animation)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *Animation = NULL;
    DPRINT1("Animation %d is not implemented\n", AnimationId);
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
void
WINAPI
DUserStopAnimation(
    _In_opt_ DUser::Gadget* Subject,
    _In_ PRID Animation)
{
    /* Nothing is ever animating, so there is nothing to stop */
}

DUSER_API
BOOL
WINAPI
DUserStopPVLAnimation(
    _In_ UINT Command,
    _In_ HGADGET Gadget,
    _In_ UINT Property,
    _In_ bool IsComplete)
{
    /* Nothing is ever animating, so there is nothing to stop */
    return TRUE;
}

DUSER_API
BOOL
WINAPI
ScheduleGadgetTransitions(
    _In_ UINT First,
    _In_ UINT Count,
    _In_reads_opt_(Count) GTRANS_DESC* Transitions,
    _In_opt_ HGADGET Gadget,
    _Out_opt_ TransitionStoryboardInfo* Storyboard)
{
    /* Reports success so DirectDesktop keeps going without transitions */
    DPRINT("Gadget transitions are not implemented\n");
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetTransitionVisualProperties(
    _In_ UINT First,
    _In_ UINT Count,
    _In_reads_opt_(Count) GTRANS_DESC* Transitions)
{
    /* Reports success so DirectDesktop keeps going without transitions */
    DPRINT("Transition visual properties are not implemented\n");
    return TRUE;
}

DUSER_API
BOOL
WINAPI
EnsureGadgetTransInitialized()
{
    DPRINT1("Gadget transitions are not implemented\n");
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
EnsureAnimationsEnabled()
{
    SetLastError(E_FAIL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
GadgetTransSettingChanged()
{
    DPRINT1("Gadget transitions are not implemented\n");
    SetLastError(E_FAIL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
ChangeCurrentAnimationScenario(
    _In_ bool IsEntering,
    _In_opt_ const GUID* Scenario)
{
    DPRINT1("Animation scenarios are not implemented\n");
    return FALSE;
}

DUSER_API
BOOL
WINAPI
BeginHideInputPaneAnimation()
{
    DPRINT1("Input pane animations are not implemented\n");
    return FALSE;
}

DUSER_API
BOOL
WINAPI
BeginShowInputPaneAnimation()
{
    DPRINT1("Input pane animations are not implemented\n");
    return FALSE;
}

DUSER_API
BOOL
WINAPI
EndInputPaneAnimation()
{
    DPRINT1("Input pane animations are not implemented\n");
    return FALSE;
}

DUSER_API
BOOL
WINAPI
ClearTopmostVisual(
    _In_opt_ void* Visual)
{
    DPRINT1("Transition visuals are not implemented\n");
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
RemoveClippingImmunityFromVisual(
    _In_ HGADGET Gadget)
{
    DPRINT1("Transition visuals are not implemented\n");
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
GetGadgetVisual(
    _In_ UINT Command,
    _In_ HGADGET Gadget,
    _Outptr_opt_result_maybenull_ void** Visual,
    _Outptr_opt_result_maybenull_ void** ContentVisual,
    _Outptr_opt_result_maybenull_ void** ClipVisual)
{
    if (Visual)
        *Visual = NULL;
    if (ContentVisual)
        *ContentVisual = NULL;
    if (ClipVisual)
        *ClipVisual = NULL;

    /* Reports success with no visuals so DirectDesktop keeps going */
    return TRUE;
}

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
    _Outptr_opt_result_maybenull_ IUnknown** Surface)
{
    if (VisualCount)
        *VisualCount = 0;
    if (Visual)
        *Visual = NULL;
    if (ContentVisual)
        *ContentVisual = NULL;
    if (ClipVisual)
        *ClipVisual = NULL;
    if (Surface)
        *Surface = NULL;

    DPRINT1("Transition visuals are not implemented\n");
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
DestroyPendingDCVisuals()
{
    /* Visuals are never queued for destruction */
    return TRUE;
}

DUSER_API
BOOL
WINAPI
ReleaseDetachedObjects(
    _In_ UINT First,
    _In_ UINT Count)
{
    /* DetachGadgetVisuals never hands out objects */
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetAtlasingHints(
    _In_opt_ SIZE* AtlasSize,
    _In_opt_ RECT* Region0,
    _In_opt_ RECT* Region1,
    _In_opt_ RECT* Region2,
    _In_opt_ RECT* Region3,
    _In_opt_ RECT* Region4)
{
    DPRINT1("Surface atlasing is not implemented\n");
    return FALSE;
}

DUSER_API
BOOL
WINAPI
SetHardwareDeviceUsage(
    _In_ BOOL UseHardware)
{
    s_UseHardwareDevice = UseHardware;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
SetMinimumDCompVersion(
    _In_ UINT Version)
{
    /* Only ever raised */
    if (Version > s_MinimumDCompVersion)
        s_MinimumDCompVersion = Version;

    return TRUE;
}

DUSER_API
BOOL
WINAPI
FreeGdiDxInteropStagingBuffer()
{
    /* GDI content reaches the composition surface directly, no staging buffer exists */
    return TRUE;
}

DUSER_API
BOOL
WINAPI
BuildDropTarget(
    _In_ HGADGET Root,
    _In_ HWND Hwnd)
{
    DPRINT1("Drop targets are not implemented\n");
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
CustomGadgetHitTestQuery(
    _In_ UINT Command,
    _In_ HGADGET Gadget,
    _Inout_ GMSG_QUERYHITTEST* Query)
{
    DPRINT1("Custom hit testing is not implemented\n");
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
BOOL
WINAPI
FindGadgetTargetingInfo(
    _In_ HGADGET Gadget,
    _In_ struct tagTOUCH_HIT_TESTING_INPUT* Input,
    _In_ UINT Flags,
    _Out_ struct tagTOUCH_HIT_TESTING_PROXIMITY_EVALUATION* Evaluation,
    _In_ POINT Adjusted)
{
    /* The reference reports FALSE even after filling in the evaluation */
    DPRINT1("Touch targeting is not implemented\n");
    SetLastError(E_NOTIMPL);
    return FALSE;
}

DUSER_API
void*
WINAPI
GetDebug()
{
    DPRINT1("The debug interface is not implemented\n");
    return NULL;
}

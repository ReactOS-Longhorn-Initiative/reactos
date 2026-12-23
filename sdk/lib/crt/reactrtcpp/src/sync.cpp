/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Slim lock and condition variable wrappers, thread exit callbacks
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <rtcpp/sync.h>
#include <rtcpp/throw.h>
#include <new>
#include <cstdlib>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>
#include <winnt.h>

static_assert(sizeof(std::_Rt_srw_storage) == sizeof(SRWLOCK), "slim lock storage size");
static_assert(sizeof(std::_Rt_cv_storage) == sizeof(CONDITION_VARIABLE), "condition variable storage size");

#define RTCPP_SRW(Lock) reinterpret_cast<PSRWLOCK>(Lock)
#define RTCPP_CV(Cv) reinterpret_cast<PCONDITION_VARIABLE>(Cv)

void
std::_Rt_srw_lock(
    _Rt_srw_storage *Lock) noexcept
{
    AcquireSRWLockExclusive(RTCPP_SRW(Lock));
}

bool
std::_Rt_srw_try_lock(
    _Rt_srw_storage *Lock) noexcept
{
    return TryAcquireSRWLockExclusive(RTCPP_SRW(Lock)) != FALSE;
}

void
std::_Rt_srw_unlock(
    _Rt_srw_storage *Lock) noexcept
{
    ReleaseSRWLockExclusive(RTCPP_SRW(Lock));
}

void
std::_Rt_srw_lock_shared(
    _Rt_srw_storage *Lock) noexcept
{
    AcquireSRWLockShared(RTCPP_SRW(Lock));
}

bool
std::_Rt_srw_try_lock_shared(
    _Rt_srw_storage *Lock) noexcept
{
    return TryAcquireSRWLockShared(RTCPP_SRW(Lock)) != FALSE;
}

void
std::_Rt_srw_unlock_shared(
    _Rt_srw_storage *Lock) noexcept
{
    ReleaseSRWLockShared(RTCPP_SRW(Lock));
}

bool
std::_Rt_cv_wait(
    _Rt_cv_storage *Cv,
    _Rt_srw_storage *Lock,
    unsigned long Milliseconds,
    bool Shared) noexcept
{
    if (SleepConditionVariableSRW(RTCPP_CV(Cv), RTCPP_SRW(Lock), Milliseconds, Shared ? CONDITION_VARIABLE_LOCKMODE_SHARED : 0))
        return true;

    /* Anything but a timeout counts as a spurious wake, so callers recheck */
    return GetLastError() != ERROR_TIMEOUT;
}

void
std::_Rt_cv_notify_one(
    _Rt_cv_storage *Cv) noexcept
{
    WakeConditionVariable(RTCPP_CV(Cv));
}

void
std::_Rt_cv_notify_all(
    _Rt_cv_storage *Cv) noexcept
{
    WakeAllConditionVariable(RTCPP_CV(Cv));
}

unsigned long
std::_Rt_current_thread_id() noexcept
{
    return GetCurrentThreadId();
}

/*
 * Thread exit callbacks. Each thread keeps a list in a TLS slot. Threads started by std::thread run it
 * when their function returns; any other thread runs it from the image's TLS callback.
 */
namespace
{
    struct RTCPP_EXIT_NODE
    {
        void (*Routine)(void *);
        void *Context;
        RTCPP_EXIT_NODE *Next;
    };

    volatile LONG RtcppExitSlot = static_cast<LONG>(TLS_OUT_OF_INDEXES);

    DWORD
    RtcppGetExitSlot() noexcept
    {
        DWORD Slot = static_cast<DWORD>(RtcppExitSlot);
        DWORD Fresh;

        if (Slot != TLS_OUT_OF_INDEXES)
            return Slot;

        Fresh = TlsAlloc();
        if (Fresh == TLS_OUT_OF_INDEXES)
            return Fresh;

        Slot = static_cast<DWORD>(InterlockedCompareExchange(&RtcppExitSlot, static_cast<LONG>(Fresh), static_cast<LONG>(TLS_OUT_OF_INDEXES)));
        if (Slot == TLS_OUT_OF_INDEXES)
            return Fresh;

        /* Another thread won the race */
        TlsFree(Fresh);
        return Slot;
    }

    /* Runs in registration order; callbacks may register more */
    void
    RtcppRunExitList() noexcept
    {
        DWORD Slot = static_cast<DWORD>(RtcppExitSlot);

        if (Slot == TLS_OUT_OF_INDEXES)
            return;

        for (;;)
        {
            RTCPP_EXIT_NODE *Head = static_cast<RTCPP_EXIT_NODE *>(TlsGetValue(Slot));
            RTCPP_EXIT_NODE *Ordered = nullptr;

            if (!Head)
                return;
            TlsSetValue(Slot, nullptr);

            while (Head)
            {
                RTCPP_EXIT_NODE *Next = Head->Next;
                Head->Next = Ordered;
                Ordered = Head;
                Head = Next;
            }

            while (Ordered)
            {
                RTCPP_EXIT_NODE *Next = Ordered->Next;
                Ordered->Routine(Ordered->Context);
                free(Ordered);
                Ordered = Next;
            }
        }
    }

    VOID
    NTAPI
    RtcppTlsCallback(
        PVOID Module,
        DWORD Reason,
        PVOID Reserved)
    {
        (void)Module;
        (void)Reserved;
        if (Reason == DLL_THREAD_DETACH)
            RtcppRunExitList();
    }
}

void
std::_Rt_at_thread_exit(
    void (*Routine)(void *),
    void *Context)
{
    DWORD Slot = RtcppGetExitSlot();
    RTCPP_EXIT_NODE *Node;

    if (Slot == TLS_OUT_OF_INDEXES)
        _Rt_throw_bad_alloc();

    Node = static_cast<RTCPP_EXIT_NODE *>(malloc(sizeof(*Node)));
    if (!Node)
        _Rt_throw_bad_alloc();

    Node->Routine = Routine;
    Node->Context = Context;
    Node->Next = static_cast<RTCPP_EXIT_NODE *>(TlsGetValue(Slot));
    TlsSetValue(Slot, Node);
}

void
std::_Rt_run_thread_exit_callbacks() noexcept
{
    RtcppRunExitList();
}

/* The CRT's TLS directory calls every pointer between .CRT$XLA and .CRT$XLZ */
#pragma section(".CRT$XLR", long, read)
extern "C" __declspec(allocate(".CRT$XLR")) const PIMAGE_TLS_CALLBACK RtcppTlsCallbackEntry = RtcppTlsCallback;

#ifdef _M_IX86
#pragma comment(linker, "/INCLUDE:_RtcppTlsCallbackEntry")
#else
#pragma comment(linker, "/INCLUDE:RtcppTlsCallbackEntry")
#endif

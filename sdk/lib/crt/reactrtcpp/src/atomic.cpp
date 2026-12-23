/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Lock table for atomics that are not lock free, and atomic wait and notify
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <atomic>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>

#define RTCPP_TABLE_SIZE 64

typedef BOOL (WINAPI *PRTCPP_WAIT_ON_ADDRESS)(volatile VOID *Address, PVOID CompareAddress, SIZE_T AddressSize, DWORD Milliseconds);
typedef VOID (WINAPI *PRTCPP_WAKE_BY_ADDRESS)(PVOID Address);

namespace
{
    struct alignas(64) RTCPP_SPIN_LOCK
    {
        volatile LONG Value;
    };

    /* Fallback for waits WaitOnAddress cannot take: a slim lock and condition variable per bucket */
    struct alignas(64) RTCPP_WAIT_BUCKET
    {
        SRWLOCK Lock;
        CONDITION_VARIABLE Condition;
        volatile LONG Waiters;
    };

    RTCPP_SPIN_LOCK RtcppSpinLocks[RTCPP_TABLE_SIZE];
    RTCPP_WAIT_BUCKET RtcppWaitBuckets[RTCPP_TABLE_SIZE];

    /* 0 not probed yet, 1 absent, 2 present */
    volatile LONG RtcppCmpxchg16bState;
    volatile LONG RtcppWaitApiState;
    PRTCPP_WAIT_ON_ADDRESS RtcppWaitOnAddress;
    PRTCPP_WAKE_BY_ADDRESS RtcppWakeByAddressSingle;
    PRTCPP_WAKE_BY_ADDRESS RtcppWakeByAddressAll;

    ULONG
    RtcppHashAddress(
        const volatile void *Address) noexcept
    {
        ULONG_PTR Value = reinterpret_cast<ULONG_PTR>(Address);

        Value ^= Value >> 12;
        return static_cast<ULONG>((Value >> 3) % RTCPP_TABLE_SIZE);
    }

    /* Older kernel32 builds lack these exports; Windows keeps them in kernelbase */
    bool
    RtcppHaveWaitApi() noexcept
    {
        LONG State = RtcppWaitApiState;

        if (State == 0)
        {
            static const wchar_t *const Modules[] = { L"kernel32.dll", L"kernelbase.dll" };

            State = 1;
            for (const wchar_t *Name : Modules)
            {
                HMODULE Module = GetModuleHandleW(Name);
                if (!Module)
                    continue;

                FARPROC Wait = GetProcAddress(Module, "WaitOnAddress");
                FARPROC Single = GetProcAddress(Module, "WakeByAddressSingle");
                FARPROC All = GetProcAddress(Module, "WakeByAddressAll");
                if (Wait && Single && All)
                {
                    RtcppWaitOnAddress = reinterpret_cast<PRTCPP_WAIT_ON_ADDRESS>(reinterpret_cast<void *>(Wait));
                    RtcppWakeByAddressSingle = reinterpret_cast<PRTCPP_WAKE_BY_ADDRESS>(reinterpret_cast<void *>(Single));
                    RtcppWakeByAddressAll = reinterpret_cast<PRTCPP_WAKE_BY_ADDRESS>(reinterpret_cast<void *>(All));
                    State = 2;
                    break;
                }
            }

            /* Publishes the pointers before the state; racing threads store the same values */
            InterlockedExchange(&RtcppWaitApiState, State);
        }
        return State == 2;
    }

    bool
    RtcppUseWaitApi(
        SIZE_T Size) noexcept
    {
        return (Size == 1 || Size == 2 || Size == 4 || Size == 8) && RtcppHaveWaitApi();
    }

    void
    RtcppNotify(
        const volatile void *Address,
        SIZE_T Size,
        bool All) noexcept
    {
        if (RtcppUseWaitApi(Size))
        {
            if (All)
                RtcppWakeByAddressAll(const_cast<void *>(Address));
            else
                RtcppWakeByAddressSingle(const_cast<void *>(Address));
            return;
        }

        RTCPP_WAIT_BUCKET *Bucket = &RtcppWaitBuckets[RtcppHashAddress(Address)];

        /* A locked read orders this against the store the caller just made */
        if (InterlockedOr(&Bucket->Waiters, 0) == 0)
            return;

        /* Buckets are shared between addresses, so everyone rechecks */
        AcquireSRWLockExclusive(&Bucket->Lock);
        WakeAllConditionVariable(&Bucket->Condition);
        ReleaseSRWLockExclusive(&Bucket->Lock);
    }
}

void
std::_Rt_atomic_lock(
    const volatile void *Address) noexcept
{
    volatile LONG *Lock = &RtcppSpinLocks[RtcppHashAddress(Address)].Value;
    ULONG Spins = 0;

    while (InterlockedExchange(Lock, 1) != 0)
    {
        while (*Lock != 0)
        {
            /* Yield once spinning stops paying off, which matters on one processor */
            if (++Spins < 64)
                _mm_pause();
            else if (Spins < 256)
                SwitchToThread();
            else
                Sleep(1);
        }
    }
}

void
std::_Rt_atomic_unlock(
    const volatile void *Address) noexcept
{
    InterlockedExchange(&RtcppSpinLocks[RtcppHashAddress(Address)].Value, 0);
}

bool
std::_Rt_atomic_has_cmpxchg16b() noexcept
{
    LONG State = RtcppCmpxchg16bState;

    if (State == 0)
    {
        int Info[4];

        __cpuid(Info, 1);
        State = (Info[2] & (1 << 13)) ? 2 : 1;
        RtcppCmpxchg16bState = State;
    }
    return State == 2;
}

bool
std::_Rt_atomic_wait(
    const volatile void *Address,
    const void *Compare,
    size_t Size,
    unsigned long Milliseconds) noexcept
{
    if (RtcppUseWaitApi(Size))
    {
        if (RtcppWaitOnAddress(const_cast<volatile void *>(Address), const_cast<void *>(Compare), Size, Milliseconds))
            return true;
        return GetLastError() != ERROR_TIMEOUT;
    }

    RTCPP_WAIT_BUCKET *Bucket = &RtcppWaitBuckets[RtcppHashAddress(Address)];
    bool Woken = true;

    AcquireSRWLockExclusive(&Bucket->Lock);
    InterlockedIncrement(&Bucket->Waiters);

    /* A notifier takes the bucket lock after its store, so this check cannot miss it */
    if (memcmp(const_cast<const void *>(Address), Compare, Size) == 0)
    {
        if (!SleepConditionVariableSRW(&Bucket->Condition, &Bucket->Lock, Milliseconds, 0) && GetLastError() == ERROR_TIMEOUT)
            Woken = false;
    }

    InterlockedDecrement(&Bucket->Waiters);
    ReleaseSRWLockExclusive(&Bucket->Lock);
    return Woken;
}

void
std::_Rt_atomic_notify_one(
    const volatile void *Address,
    size_t Size) noexcept
{
    RtcppNotify(Address, Size, false);
}

void
std::_Rt_atomic_notify_all(
    const volatile void *Address,
    size_t Size) noexcept
{
    RtcppNotify(Address, Size, true);
}

/* Test hook: false forces the bucket table, as on kernel32 builds without WaitOnAddress; only call it
   while no thread is waiting */
namespace std
{
    void _Rt_atomic_set_wait_api(bool Enable) noexcept;
}

void
std::_Rt_atomic_set_wait_api(
    bool Enable) noexcept
{
    InterlockedExchange(&RtcppWaitApiState, Enable ? 0 : 1);
}

/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Lock table for the atomic shared_ptr free functions, and shared_ptr throw helpers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <memory>
#include <intrin.h>

namespace
{
    /* Spin locks picked by address, so unrelated shared_ptr objects rarely contend */
    volatile long RtcppSharedPtrLocks[64];

    volatile long *
    RtcppLockFor(
        const void *Address) noexcept
    {
        const auto Value = reinterpret_cast<std::uintptr_t>(Address);
        return &RtcppSharedPtrLocks[(Value >> 4) % (sizeof(RtcppSharedPtrLocks) / sizeof(RtcppSharedPtrLocks[0]))];
    }
}

void
std::_Rt_shared_ptr_lock(
    const void *Address) noexcept
{
    volatile long *Lock = RtcppLockFor(Address);

    while (_InterlockedExchange(Lock, 1) != 0)
    {
        while (*Lock)
            _mm_pause();
    }
}

void
std::_Rt_shared_ptr_unlock(
    const void *Address) noexcept
{
    _InterlockedExchange(RtcppLockFor(Address), 0);
}

void
std::_Rt_throw_bad_weak_ptr()
{
    throw bad_weak_ptr();
}

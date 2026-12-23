/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Helpers shared by the container tests; everything sits in an unnamed namespace
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <cstddef>
#include <new>
#include <type_traits>

namespace
{
/* Small deterministic generator so the randomized tests repeat exactly */
struct RtcppRng
{
    unsigned long long State;

    unsigned
    Next()
    {
        State = State * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<unsigned>(State >> 33);
    }

    unsigned
    Below(
        unsigned Limit)
    {
        return Next() % Limit;
    }
};

struct RtcppAllocStats
{
    long Live = 0;
    long Allocations = 0;
};

/* Stateful allocator: allocators with different ids are unequal, and all of them count into Stats */
template <class Ty, bool Pocca = false, bool Pocma = false, bool Pocs = false>
struct RtcppAlloc
{
    using value_type = Ty;
    using propagate_on_container_copy_assignment = std::bool_constant<Pocca>;
    using propagate_on_container_move_assignment = std::bool_constant<Pocma>;
    using propagate_on_container_swap = std::bool_constant<Pocs>;

    template <class Other>
    struct rebind
    {
        using other = RtcppAlloc<Other, Pocca, Pocma, Pocs>;
    };

    int Id;
    RtcppAllocStats *Stats;

    RtcppAlloc(
        int NewId,
        RtcppAllocStats *NewStats) noexcept : Id(NewId), Stats(NewStats)
    {
    }

    template <class Other>
    RtcppAlloc(
        const RtcppAlloc<Other, Pocca, Pocma, Pocs> &Source) noexcept : Id(Source.Id), Stats(Source.Stats)
    {
    }

    Ty *
    allocate(
        std::size_t Count)
    {
        Stats->Live += static_cast<long>(Count);
        ++Stats->Allocations;
        return static_cast<Ty *>(::operator new(Count * sizeof(Ty)));
    }

    void
    deallocate(
        Ty *Block,
        std::size_t Count) noexcept
    {
        Stats->Live -= static_cast<long>(Count);
        ::operator delete(Block);
    }

    template <class Other>
    friend bool
    operator==(
        const RtcppAlloc &Left,
        const RtcppAlloc<Other, Pocca, Pocma, Pocs> &Right) noexcept
    {
        return Left.Id == Right.Id;
    }
};

/* Copies throw once the countdown reaches zero; Live tracks objects for leak checks */
struct RtcppThrower
{
    static inline int CopiesLeft = -1;
    static inline int Live = 0;

    int Value;

    RtcppThrower(
        int NewValue) : Value(NewValue)
    {
        ++Live;
    }

    RtcppThrower(
        const RtcppThrower &Source) : Value(Source.Value)
    {
        if (CopiesLeft >= 0 && CopiesLeft-- == 0)
            throw 42;
        ++Live;
    }

    RtcppThrower &operator=(const RtcppThrower &) = default;

    ~RtcppThrower()
    {
        --Live;
    }

    friend bool
    operator==(
        const RtcppThrower &Left,
        const RtcppThrower &Right) noexcept
    {
        return Left.Value == Right.Value;
    }

    friend bool
    operator<(
        const RtcppThrower &Left,
        const RtcppThrower &Right) noexcept
    {
        return Left.Value < Right.Value;
    }
};
}

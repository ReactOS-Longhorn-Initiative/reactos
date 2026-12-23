/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Throwing and aligned allocation functions and the new handler
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

/*
 * msvcrt's operator new returns null on failure and cpprt supplies the nothrow and sized scalar
 * forms, so this file adds only the throwing, aligned and sized array ones.
 */

#include <new>
#include <cstdlib>
#include <malloc.h>
#include <intrin.h>
#include <rtcpp/throw.h>

namespace
{
    std::new_handler volatile RtcppNewHandler;
}

std::new_handler
std::set_new_handler(
    new_handler Handler) noexcept
{
    return reinterpret_cast<new_handler>(
        _InterlockedExchangePointer(reinterpret_cast<void *volatile *>(&RtcppNewHandler), reinterpret_cast<void *>(Handler)));
}

std::new_handler
std::get_new_handler() noexcept
{
    return reinterpret_cast<new_handler>(
        _InterlockedCompareExchangePointer(reinterpret_cast<void *volatile *>(&RtcppNewHandler), nullptr, nullptr));
}

/* Retries through the new handler until memory comes back or there is no handler left */
static
void *
RtcppAllocate(
    std::size_t Size,
    std::size_t Alignment)
{
    void *Block;

    if (Size == 0)
        Size = 1;

    for (;;)
    {
        Block = Alignment ? _aligned_malloc(Size, Alignment) : malloc(Size);
        if (Block)
            return Block;

        std::new_handler Handler = std::get_new_handler();
        if (!Handler)
            std::_Rt_throw_bad_alloc();
        Handler();
    }
}

static
std::size_t
RtcppAlignment(
    std::align_val_t Align)
{
    return static_cast<std::size_t>(Align);
}

void *
operator new(
    std::size_t Size)
{
    return RtcppAllocate(Size, 0);
}

void *
operator new[](
    std::size_t Size)
{
    return RtcppAllocate(Size, 0);
}

void *
operator new(
    std::size_t Size,
    std::align_val_t Align)
{
    return RtcppAllocate(Size, RtcppAlignment(Align));
}

void *
operator new[](
    std::size_t Size,
    std::align_val_t Align)
{
    return RtcppAllocate(Size, RtcppAlignment(Align));
}

void *
operator new(
    std::size_t Size,
    std::align_val_t Align,
    const std::nothrow_t &) noexcept
{
    try
    {
        return RtcppAllocate(Size, RtcppAlignment(Align));
    }
    catch (...)
    {
        return nullptr;
    }
}

void *
operator new[](
    std::size_t Size,
    std::align_val_t Align,
    const std::nothrow_t &) noexcept
{
    try
    {
        return RtcppAllocate(Size, RtcppAlignment(Align));
    }
    catch (...)
    {
        return nullptr;
    }
}

void
operator delete[](
    void *Pointer,
    std::size_t) noexcept
{
    free(Pointer);
}

void
operator delete(
    void *Pointer,
    std::align_val_t) noexcept
{
    _aligned_free(Pointer);
}

void
operator delete[](
    void *Pointer,
    std::align_val_t) noexcept
{
    _aligned_free(Pointer);
}

void
operator delete(
    void *Pointer,
    std::size_t,
    std::align_val_t) noexcept
{
    _aligned_free(Pointer);
}

void
operator delete[](
    void *Pointer,
    std::size_t,
    std::align_val_t) noexcept
{
    _aligned_free(Pointer);
}

void
operator delete(
    void *Pointer,
    std::align_val_t,
    const std::nothrow_t &) noexcept
{
    _aligned_free(Pointer);
}

void
operator delete[](
    void *Pointer,
    std::align_val_t,
    const std::nothrow_t &) noexcept
{
    _aligned_free(Pointer);
}

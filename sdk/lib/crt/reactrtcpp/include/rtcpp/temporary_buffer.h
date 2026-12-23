/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     get_temporary_buffer and the scratch storage the adaptive algorithms ask for
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <new>
#include <utility>

namespace std
{
    template <class _Ty>
    inline constexpr bool _Rt_temporary_overaligned = alignof(_Ty) > __STDCPP_DEFAULT_NEW_ALIGNMENT__;

    /* Asks for _Count objects worth of raw storage, halving the request until it fits or reaches zero */
    template <class _Ty>
    _Ty *
    _Rt_allocate_temporary(
        ptrdiff_t &_Count) noexcept
    {
        const ptrdiff_t _Limit = static_cast<ptrdiff_t>(static_cast<size_t>(-1) / 2 / sizeof(_Ty));

        if (_Count > _Limit)
            _Count = _Limit;

        while (_Count > 0)
        {
            const size_t _Bytes = static_cast<size_t>(_Count) * sizeof(_Ty);
            void *_Storage;

            if constexpr (_Rt_temporary_overaligned<_Ty>)
                _Storage = ::operator new(_Bytes, static_cast<align_val_t>(alignof(_Ty)), nothrow);
            else
                _Storage = ::operator new(_Bytes, nothrow);

            if (_Storage)
                return static_cast<_Ty *>(_Storage);
            _Count /= 2;
        }
        _Count = 0;
        return nullptr;
    }

    template <class _Ty>
    void
    _Rt_free_temporary(
        _Ty *_Pointer) noexcept
    {
        if constexpr (_Rt_temporary_overaligned<_Ty>)
            ::operator delete(static_cast<void *>(_Pointer), static_cast<align_val_t>(alignof(_Ty)));
        else
            ::operator delete(static_cast<void *>(_Pointer));
    }

    /* Deprecated in C++17 and still declared by <memory> */
    template <class _Ty>
    _RTCPP_NODISCARD pair<_Ty *, ptrdiff_t>
    get_temporary_buffer(
        ptrdiff_t _Count) noexcept
    {
        _Ty *_Pointer = std::_Rt_allocate_temporary<_Ty>(_Count);
        return pair<_Ty *, ptrdiff_t>(_Pointer, _Count);
    }

    template <class _Ty>
    void
    return_temporary_buffer(
        _Ty *_Pointer)
    {
        if (_Pointer)
            std::_Rt_free_temporary(_Pointer);
    }

    /* Raw storage owned for the length of one algorithm call; it never holds live objects when it dies */
    template <class _Ty>
    class _Rt_temp_buffer
    {
    public:
        explicit _Rt_temp_buffer(
            ptrdiff_t _Wanted) noexcept
            : _Capacity(_Wanted)
        {
            _Data = std::_Rt_allocate_temporary<_Ty>(_Capacity);
        }

        _Rt_temp_buffer(const _Rt_temp_buffer &) = delete;
        _Rt_temp_buffer &operator=(const _Rt_temp_buffer &) = delete;

        ~_Rt_temp_buffer()
        {
            if (_Data)
                std::_Rt_free_temporary(_Data);
        }

        _Ty *_Rt_data() const noexcept { return _Data; }
        ptrdiff_t _Rt_capacity() const noexcept { return _Capacity; }

    private:
        _Ty *_Data;
        ptrdiff_t _Capacity;
    };
}

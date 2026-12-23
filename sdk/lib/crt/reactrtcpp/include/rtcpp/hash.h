/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     std::hash and its scalar specializations, shared by <functional> and the containers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>

namespace std
{
    /* FNV-1a, 64 or 32 bit to match size_t */
    inline constexpr size_t _Rt_hash_offset = sizeof(size_t) == 8 ? static_cast<size_t>(14695981039346656037ULL) : 2166136261U;
    inline constexpr size_t _Rt_hash_prime = sizeof(size_t) == 8 ? static_cast<size_t>(1099511628211ULL) : 16777619U;

    _RTCPP_NODISCARD constexpr size_t
    _Rt_hash_append(
        size_t _Hash,
        const unsigned char *_Bytes,
        size_t _Count) noexcept
    {
        for (size_t _Index = 0; _Index < _Count; ++_Index)
        {
            _Hash ^= static_cast<size_t>(_Bytes[_Index]);
            _Hash *= _Rt_hash_prime;
        }
        return _Hash;
    }

    _RTCPP_NODISCARD inline size_t
    _Rt_hash_bytes(
        const void *_Data,
        size_t _Count) noexcept
    {
        return _Rt_hash_append(_Rt_hash_offset, static_cast<const unsigned char *>(_Data), _Count);
    }

    template <class _Ty>
    _RTCPP_NODISCARD size_t
    _Rt_hash_representation(
        const _Ty &_Value) noexcept
    {
        return _Rt_hash_bytes(&_Value, sizeof(_Ty));
    }

    /* Disabled unless specialized; a disabled hash is neither constructible nor callable */
    template <class _Ty, class = void>
    struct _Rt_hash_base
    {
        _Rt_hash_base() = delete;
        _Rt_hash_base(const _Rt_hash_base &) = delete;
        _Rt_hash_base &operator=(const _Rt_hash_base &) = delete;
    };

    template <class _Ty>
    struct _Rt_hash_base<_Ty, enable_if_t<is_enum_v<_Ty>>>
    {
        _RTCPP_NODISCARD size_t
        operator()(
            _Ty _Value) const noexcept
        {
            return _Rt_hash_representation(static_cast<underlying_type_t<_Ty>>(_Value));
        }
    };

    template <class _Ty>
    struct hash : _Rt_hash_base<_Ty>
    {
    };

    template <class _Ty>
    struct _Rt_scalar_hash
    {
        _RTCPP_NODISCARD size_t
        operator()(
            _Ty _Value) const noexcept
        {
            return _Rt_hash_representation(_Value);
        }
    };

    template <> struct hash<bool> : _Rt_scalar_hash<bool> {};
    template <> struct hash<char> : _Rt_scalar_hash<char> {};
    template <> struct hash<signed char> : _Rt_scalar_hash<signed char> {};
    template <> struct hash<unsigned char> : _Rt_scalar_hash<unsigned char> {};
    template <> struct hash<wchar_t> : _Rt_scalar_hash<wchar_t> {};
    template <> struct hash<char8_t> : _Rt_scalar_hash<char8_t> {};
    template <> struct hash<char16_t> : _Rt_scalar_hash<char16_t> {};
    template <> struct hash<char32_t> : _Rt_scalar_hash<char32_t> {};
    template <> struct hash<short> : _Rt_scalar_hash<short> {};
    template <> struct hash<unsigned short> : _Rt_scalar_hash<unsigned short> {};
    template <> struct hash<int> : _Rt_scalar_hash<int> {};
    template <> struct hash<unsigned int> : _Rt_scalar_hash<unsigned int> {};
    template <> struct hash<long> : _Rt_scalar_hash<long> {};
    template <> struct hash<unsigned long> : _Rt_scalar_hash<unsigned long> {};
    template <> struct hash<long long> : _Rt_scalar_hash<long long> {};
    template <> struct hash<unsigned long long> : _Rt_scalar_hash<unsigned long long> {};

    /* +0.0 and -0.0 compare equal, so they must hash equal */
    template <class _Ty>
    struct _Rt_floating_hash
    {
        _RTCPP_NODISCARD size_t
        operator()(
            _Ty _Value) const noexcept
        {
            return _Rt_hash_representation(_Value == 0 ? _Ty(0) : _Value);
        }
    };

    template <> struct hash<float> : _Rt_floating_hash<float> {};
    template <> struct hash<double> : _Rt_floating_hash<double> {};
    template <> struct hash<long double> : _Rt_floating_hash<long double> {};

    template <class _Ty>
    struct hash<_Ty *>
    {
        _RTCPP_NODISCARD size_t
        operator()(
            _Ty *_Value) const noexcept
        {
            return _Rt_hash_representation(_Value);
        }
    };

    template <>
    struct hash<nullptr_t>
    {
        _RTCPP_NODISCARD size_t
        operator()(
            nullptr_t) const noexcept
        {
            void *_Null = nullptr;
            return _Rt_hash_representation(_Null);
        }
    };

    /* True when hash<_Key> is enabled, which optional, variant and the containers check */
    template <class _Key>
    inline constexpr bool _Rt_is_hash_enabled = is_default_constructible_v<hash<_Key>>;
}

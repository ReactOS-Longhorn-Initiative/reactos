/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     char_traits, shared by <string_view>, <string> and the streams
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <compare>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <iosfwd>

namespace std
{
    using streamoff = long long;
    using streamsize = long long;

    /* The operations every character type shares; the runtime paths use the C library where it helps */
    template <class _Elem, class _Int>
    struct _Rt_char_traits_base
    {
        using char_type = _Elem;
        using int_type = _Int;
        using off_type = streamoff;
        using pos_type = streampos;
        using state_type = mbstate_t;
        using comparison_category = strong_ordering;

        static constexpr void
        assign(
            char_type &_Target,
            const char_type &_Value) noexcept
        {
            _Target = _Value;
        }

        _RTCPP_NODISCARD static constexpr bool
        eq(
            char_type _Left,
            char_type _Right) noexcept
        {
            return _Left == _Right;
        }

        _RTCPP_NODISCARD static constexpr int
        compare(
            const char_type *_Left,
            const char_type *_Right,
            size_t _Count) noexcept
        {
            for (; _Count > 0; --_Count, ++_Left, ++_Right)
            {
                if (*_Left != *_Right)
                    return _Rt_lt(*_Left, *_Right) ? -1 : 1;
            }
            return 0;
        }

        _RTCPP_NODISCARD static constexpr size_t
        length(
            const char_type *_Text) noexcept
        {
            size_t _Count = 0;
            while (_Text[_Count] != char_type())
                ++_Count;
            return _Count;
        }

        _RTCPP_NODISCARD static constexpr const char_type *
        find(
            const char_type *_Text,
            size_t _Count,
            const char_type &_Value) noexcept
        {
            for (; _Count > 0; --_Count, ++_Text)
            {
                if (*_Text == _Value)
                    return _Text;
            }
            return nullptr;
        }

        static constexpr char_type *
        move(
            char_type *_Dest,
            const char_type *_Source,
            size_t _Count) noexcept
        {
            if (is_constant_evaluated())
            {
                /* Pointers into the same array compare, so the copy direction can be chosen */
                bool _Overlap_after = false;
                for (const char_type *_Scan = _Source; _Scan != _Source + _Count; ++_Scan)
                {
                    if (_Scan == _Dest)
                    {
                        _Overlap_after = true;
                        break;
                    }
                }
                if (_Overlap_after)
                {
                    for (size_t _Index = _Count; _Index > 0; --_Index)
                        _Dest[_Index - 1] = _Source[_Index - 1];
                }
                else
                {
                    for (size_t _Index = 0; _Index < _Count; ++_Index)
                        _Dest[_Index] = _Source[_Index];
                }
                return _Dest;
            }
            if (_Count)
                ::memmove(_Dest, _Source, _Count * sizeof(char_type));
            return _Dest;
        }

        static constexpr char_type *
        copy(
            char_type *_Dest,
            const char_type *_Source,
            size_t _Count) noexcept
        {
            if (is_constant_evaluated())
            {
                for (size_t _Index = 0; _Index < _Count; ++_Index)
                    _Dest[_Index] = _Source[_Index];
                return _Dest;
            }
            if (_Count)
                ::memcpy(_Dest, _Source, _Count * sizeof(char_type));
            return _Dest;
        }

        static constexpr char_type *
        assign(
            char_type *_Dest,
            size_t _Count,
            char_type _Value) noexcept
        {
            for (size_t _Index = 0; _Index < _Count; ++_Index)
                _Dest[_Index] = _Value;
            return _Dest;
        }

        _RTCPP_NODISCARD static constexpr int_type
        not_eof(
            int_type _Value) noexcept
        {
            return eq_int_type(_Value, eof()) ? static_cast<int_type>(!_Value) : _Value;
        }

        _RTCPP_NODISCARD static constexpr char_type
        to_char_type(
            int_type _Value) noexcept
        {
            return static_cast<char_type>(_Value);
        }

        _RTCPP_NODISCARD static constexpr int_type
        to_int_type(
            char_type _Value) noexcept
        {
            return static_cast<int_type>(_Value);
        }

        _RTCPP_NODISCARD static constexpr bool
        eq_int_type(
            int_type _Left,
            int_type _Right) noexcept
        {
            return _Left == _Right;
        }

        _RTCPP_NODISCARD static constexpr int_type eof() noexcept { return static_cast<int_type>(-1); }

    protected:
        _RTCPP_NODISCARD static constexpr bool
        _Rt_lt(
            char_type _Left,
            char_type _Right) noexcept
        {
            return _Left < _Right;
        }
    };

    template <class _Elem>
    struct char_traits
    {
        /* Only the specializations below exist in C++20 */
    };

    template <>
    struct char_traits<char> : _Rt_char_traits_base<char, int>
    {
        /* char compares as unsigned char, as memcmp does */
        _RTCPP_NODISCARD static constexpr bool
        lt(
            char_type _Left,
            char_type _Right) noexcept
        {
            return static_cast<unsigned char>(_Left) < static_cast<unsigned char>(_Right);
        }

        _RTCPP_NODISCARD static constexpr int
        compare(
            const char_type *_Left,
            const char_type *_Right,
            size_t _Count) noexcept
        {
            if (is_constant_evaluated())
            {
                for (; _Count > 0; --_Count, ++_Left, ++_Right)
                {
                    if (*_Left != *_Right)
                        return lt(*_Left, *_Right) ? -1 : 1;
                }
                return 0;
            }
            return _Count ? ::memcmp(_Left, _Right, _Count) : 0;
        }

        _RTCPP_NODISCARD static constexpr size_t
        length(
            const char_type *_Text) noexcept
        {
            if (is_constant_evaluated())
                return _Rt_char_traits_base::length(_Text);
            return ::strlen(_Text);
        }

        _RTCPP_NODISCARD static constexpr const char_type *
        find(
            const char_type *_Text,
            size_t _Count,
            const char_type &_Value) noexcept
        {
            if (is_constant_evaluated())
                return _Rt_char_traits_base::find(_Text, _Count, _Value);
            return _Count ? static_cast<const char_type *>(::memchr(_Text, static_cast<unsigned char>(_Value), _Count)) : nullptr;
        }

        static constexpr char_type *
        assign(
            char_type *_Dest,
            size_t _Count,
            char_type _Value) noexcept
        {
            if (is_constant_evaluated())
                return _Rt_char_traits_base::assign(_Dest, _Count, _Value);
            if (_Count)
                ::memset(_Dest, static_cast<unsigned char>(_Value), _Count);
            return _Dest;
        }

        using _Rt_char_traits_base::assign;

        _RTCPP_NODISCARD static constexpr int_type
        to_int_type(
            char_type _Value) noexcept
        {
            return static_cast<unsigned char>(_Value);
        }
    };

    template <>
    struct char_traits<wchar_t> : _Rt_char_traits_base<wchar_t, wint_t>
    {
        _RTCPP_NODISCARD static constexpr bool
        lt(
            char_type _Left,
            char_type _Right) noexcept
        {
            return _Left < _Right;
        }

        _RTCPP_NODISCARD static constexpr size_t
        length(
            const char_type *_Text) noexcept
        {
            if (is_constant_evaluated())
                return _Rt_char_traits_base::length(_Text);
            return ::wcslen(_Text);
        }

        _RTCPP_NODISCARD static constexpr int_type eof() noexcept { return static_cast<int_type>(0xFFFF); }

        _RTCPP_NODISCARD static constexpr int_type
        not_eof(
            int_type _Value) noexcept
        {
            return _Value == eof() ? static_cast<int_type>(!_Value) : _Value;
        }
    };

    template <>
    struct char_traits<char8_t> : _Rt_char_traits_base<char8_t, unsigned int>
    {
        _RTCPP_NODISCARD static constexpr bool
        lt(
            char_type _Left,
            char_type _Right) noexcept
        {
            return _Left < _Right;
        }
    };

    template <>
    struct char_traits<char16_t> : _Rt_char_traits_base<char16_t, uint_least16_t>
    {
        using pos_type = u16streampos;

        _RTCPP_NODISCARD static constexpr bool
        lt(
            char_type _Left,
            char_type _Right) noexcept
        {
            return _Left < _Right;
        }

        _RTCPP_NODISCARD static constexpr int_type eof() noexcept { return static_cast<int_type>(0xFFFF); }

        _RTCPP_NODISCARD static constexpr int_type
        not_eof(
            int_type _Value) noexcept
        {
            return _Value == eof() ? static_cast<int_type>(!_Value) : _Value;
        }
    };

    template <>
    struct char_traits<char32_t> : _Rt_char_traits_base<char32_t, uint_least32_t>
    {
        using pos_type = u32streampos;

        _RTCPP_NODISCARD static constexpr bool
        lt(
            char_type _Left,
            char_type _Right) noexcept
        {
            return _Left < _Right;
        }
    };

    /* Shared by the find members of string_view and string; each takes the haystack as pointer and size */
    inline constexpr size_t _Rt_npos = static_cast<size_t>(-1);

    template <class _Traits>
    _RTCPP_NODISCARD constexpr size_t
    _Rt_text_find(
        const typename _Traits::char_type *_Text,
        size_t _Size,
        const typename _Traits::char_type *_Needle,
        size_t _Needle_size,
        size_t _Start) noexcept
    {
        if (_Needle_size > _Size || _Start > _Size - _Needle_size)
            return _Needle_size == 0 && _Start <= _Size ? _Start : _Rt_npos;
        if (_Needle_size == 0)
            return _Start;

        const auto *_Last = _Text + (_Size - _Needle_size) + 1;
        for (const auto *_Where = _Text + _Start; _Where < _Last; ++_Where)
        {
            _Where = _Traits::find(_Where, static_cast<size_t>(_Last - _Where), *_Needle);
            if (!_Where)
                return _Rt_npos;
            if (_Traits::compare(_Where, _Needle, _Needle_size) == 0)
                return static_cast<size_t>(_Where - _Text);
        }
        return _Rt_npos;
    }

    template <class _Traits>
    _RTCPP_NODISCARD constexpr size_t
    _Rt_text_rfind(
        const typename _Traits::char_type *_Text,
        size_t _Size,
        const typename _Traits::char_type *_Needle,
        size_t _Needle_size,
        size_t _Start) noexcept
    {
        if (_Needle_size > _Size)
            return _Rt_npos;

        size_t _Where = _Size - _Needle_size < _Start ? _Size - _Needle_size : _Start;
        for (;;)
        {
            if (_Traits::compare(_Text + _Where, _Needle, _Needle_size) == 0)
                return _Where;
            if (_Where == 0)
                return _Rt_npos;
            --_Where;
        }
    }

    template <class _Traits>
    _RTCPP_NODISCARD constexpr size_t
    _Rt_text_find_first_of(
        const typename _Traits::char_type *_Text,
        size_t _Size,
        const typename _Traits::char_type *_Set,
        size_t _Set_size,
        size_t _Start,
        bool _Member) noexcept
    {
        for (size_t _Where = _Start; _Where < _Size; ++_Where)
        {
            if ((_Traits::find(_Set, _Set_size, _Text[_Where]) != nullptr) == _Member)
                return _Where;
        }
        return _Rt_npos;
    }

    template <class _Traits>
    _RTCPP_NODISCARD constexpr size_t
    _Rt_text_find_last_of(
        const typename _Traits::char_type *_Text,
        size_t _Size,
        const typename _Traits::char_type *_Set,
        size_t _Set_size,
        size_t _Start,
        bool _Member) noexcept
    {
        if (_Size == 0)
            return _Rt_npos;

        for (size_t _Where = _Start < _Size - 1 ? _Start : _Size - 1;; --_Where)
        {
            if ((_Traits::find(_Set, _Set_size, _Text[_Where]) != nullptr) == _Member)
                return _Where;
            if (_Where == 0)
                return _Rt_npos;
        }
    }

    /* Lexicographic compare of two sized texts, as string and string_view define it */
    template <class _Traits>
    _RTCPP_NODISCARD constexpr int
    _Rt_text_compare(
        const typename _Traits::char_type *_Left,
        size_t _Left_size,
        const typename _Traits::char_type *_Right,
        size_t _Right_size) noexcept
    {
        const int _Result = _Traits::compare(_Left, _Right, _Left_size < _Right_size ? _Left_size : _Right_size);

        if (_Result != 0)
            return _Result;
        return _Left_size < _Right_size ? -1 : (_Left_size > _Right_size ? 1 : 0);
    }

    /* Traits without comparison_category compare as weak_ordering */
    template <class _Traits, class = void>
    struct _Rt_traits_category
    {
        using type = weak_ordering;
    };

    template <class _Traits>
    struct _Rt_traits_category<_Traits, void_t<typename _Traits::comparison_category>>
    {
        using type = typename _Traits::comparison_category;
    };

    template <class _Traits>
    using _Rt_traits_comparison_category = typename _Rt_traits_category<_Traits>::type;
}

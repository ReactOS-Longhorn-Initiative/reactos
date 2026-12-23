/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Compiler and feature configuration shared by every header
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#ifndef __cplusplus
#error ReactRTCPP headers are C++ only
#endif

#if !defined(_MSVC_LANG) && __cplusplus < 202002L
#error ReactRTCPP needs C++20
#endif

#define _RTCPP 202002L

#if defined(_CPPUNWIND) || defined(__cpp_exceptions)
#define _RTCPP_EXCEPTIONS 1
#else
#define _RTCPP_EXCEPTIONS 0
#endif

#if defined(_CPPRTTI) || defined(__GXX_RTTI)
#define _RTCPP_RTTI 1
#else
#define _RTCPP_RTTI 0
#endif

#if _RTCPP_EXCEPTIONS
#define _RTCPP_TRY try
#define _RTCPP_CATCH_ALL catch (...)
#define _RTCPP_RETHROW throw
#else
#define _RTCPP_TRY if (true)
#define _RTCPP_CATCH_ALL if (false)
#define _RTCPP_RETHROW
#endif

#define _RTCPP_NODISCARD [[nodiscard]]
#define _RTCPP_NORETURN [[noreturn]]

/* Lets placement new run during constant evaluation, which construct_at needs */
#ifdef _MSC_VER
#define _RTCPP_CONSTEXPR_NEW [[msvc::constexpr]]
#else
#define _RTCPP_CONSTEXPR_NEW
#endif

#ifdef _MSC_VER
#define _RTCPP_ALWAYS_INLINE __forceinline
#define _RTCPP_EMPTY_BASES __declspec(empty_bases)
#define _RTCPP_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#else
#define _RTCPP_ALWAYS_INLINE inline __attribute__((always_inline))
#define _RTCPP_EMPTY_BASES
#define _RTCPP_NO_UNIQUE_ADDRESS [[no_unique_address]]
#endif

/* Checks that only fire in debug builds */
#if defined(DBG) && DBG
#define _RTCPP_ASSERT(Expression, Message) ((Expression) ? (void)0 : ::std::_Rt_assert_failed(Message, __FILE__, __LINE__))
#else
#define _RTCPP_ASSERT(Expression, Message) ((void)0)
#endif

namespace std
{
    using size_t = decltype(sizeof(0));
    using ptrdiff_t = decltype(static_cast<int *>(nullptr) - static_cast<int *>(nullptr));
    using nullptr_t = decltype(nullptr);

    _RTCPP_NORETURN void _Rt_assert_failed(const char *Message, const char *File, int Line) noexcept;
}

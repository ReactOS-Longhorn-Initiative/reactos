/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Execution policy types, shared by <execution>, <algorithm> and <numeric>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>

namespace std
{
    namespace execution
    {
        /* Only the library makes policy objects */
        struct _Rt_policy_key
        {
            explicit constexpr _Rt_policy_key() = default;
        };

        class sequenced_policy
        {
        public:
            explicit constexpr sequenced_policy(_Rt_policy_key) noexcept {}
        };

        class parallel_policy
        {
        public:
            explicit constexpr parallel_policy(_Rt_policy_key) noexcept {}
        };

        class parallel_unsequenced_policy
        {
        public:
            explicit constexpr parallel_unsequenced_policy(_Rt_policy_key) noexcept {}
        };

        class unsequenced_policy
        {
        public:
            explicit constexpr unsequenced_policy(_Rt_policy_key) noexcept {}
        };

        inline constexpr sequenced_policy seq{ _Rt_policy_key() };
        inline constexpr parallel_policy par{ _Rt_policy_key() };
        inline constexpr parallel_unsequenced_policy par_unseq{ _Rt_policy_key() };
        inline constexpr unsequenced_policy unseq{ _Rt_policy_key() };
    }

    template <class _Ty>
    struct is_execution_policy : false_type
    {
    };

    template <>
    struct is_execution_policy<execution::sequenced_policy> : true_type
    {
    };

    template <>
    struct is_execution_policy<execution::parallel_policy> : true_type
    {
    };

    template <>
    struct is_execution_policy<execution::parallel_unsequenced_policy> : true_type
    {
    };

    template <>
    struct is_execution_policy<execution::unsequenced_policy> : true_type
    {
    };

    template <class _Ty>
    inline constexpr bool is_execution_policy_v = is_execution_policy<_Ty>::value;

    /* Policy overloads run in order on the calling thread, which every policy allows */
    template <class _Policy>
    concept _Rt_execution_policy = is_execution_policy_v<remove_cvref_t<_Policy>>;
}

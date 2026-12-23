/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     uniform_random_bit_generator and an unbiased bounded draw, shared by <random> and <algorithm>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>
#include <concepts>

namespace std
{
    template <class _Gen>
    concept uniform_random_bit_generator = invocable<_Gen &> && unsigned_integral<invoke_result_t<_Gen &>> && requires {
        { _Gen::min() } -> same_as<invoke_result_t<_Gen &>>;
        { _Gen::max() } -> same_as<invoke_result_t<_Gen &>>;
        requires bool_constant<(_Gen::min() < _Gen::max())>::value;
    };

    /* Uniform value in [0, _Bound) by rejection, combining draws when the generator spans less than _Bound */
    template <class _Gen>
    constexpr unsigned long long
    _Rt_uniform_below(
        _Gen &_Generator,
        unsigned long long _Bound)
    {
        using _Word = unsigned long long;
        constexpr _Word _Low = static_cast<_Word>(_Gen::min());
        constexpr _Word _Range = static_cast<_Word>(_Gen::max()) - _Low;

        if (_Bound <= 1)
            return 0;

        if constexpr (_Range == static_cast<_Word>(-1))
        {
            /* 2^64 mod _Bound values at the top would bias the result */
            const _Word _Excess = (static_cast<_Word>(-1) % _Bound + 1) % _Bound;
            for (;;)
            {
                const _Word _Draw = static_cast<_Word>(_Generator()) - _Low;
                if (_Draw <= static_cast<_Word>(-1) - _Excess)
                    return _Draw % _Bound;
            }
        }
        else
        {
            constexpr _Word _Span = _Range + 1;

            if (_Bound <= _Span)
            {
                const _Word _Accept = _Span - _Span % _Bound;
                for (;;)
                {
                    const _Word _Draw = static_cast<_Word>(_Generator()) - _Low;
                    if (_Draw < _Accept)
                        return _Draw % _Bound;
                }
            }

            for (;;)
            {
                const _Word _High = std::_Rt_uniform_below(_Generator, (_Bound - 1) / _Span + 1);
                const _Word _Draw = _High * _Span + (static_cast<_Word>(_Generator()) - _Low);
                if (_Draw < _Bound)
                    return _Draw;
            }
        }
    }
}

/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Uniform, Bernoulli, Poisson and normal family random number distributions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/random_bits.h>
#include <rtcpp/random_engine.h>
#include <limits>
#include <type_traits>

/* The SDK math.h trips C5043 against float.h and C4244 in its inline round */
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4244 5043)
#endif
#include <math.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace std
{
    template <class _Ty>
    inline constexpr bool _Rt_random_int_type =
        is_same_v<_Ty, short> || is_same_v<_Ty, int> || is_same_v<_Ty, long> || is_same_v<_Ty, long long> ||
        is_same_v<_Ty, unsigned short> || is_same_v<_Ty, unsigned int> || is_same_v<_Ty, unsigned long> ||
        is_same_v<_Ty, unsigned long long>;

    template <class _Ty>
    inline constexpr bool _Rt_random_real_type = is_same_v<_Ty, float> || is_same_v<_Ty, double> || is_same_v<_Ty, long double>;

    inline constexpr double _Rt_random_pi = 3.14159265358979323846;

    /* log(1 + x) without losing the low bits of a small x */
    _RTCPP_NODISCARD inline double
    _Rt_random_log1p(
        double _Value) noexcept
    {
        const double _Sum = 1.0 + _Value;

        if (_Sum == 1.0)
            return _Value;
        return ::log(_Sum) * _Value / (_Sum - 1.0);
    }

    /* log(Gamma(x)) for x > 0: Lanczos (g = 7) below 10, Stirling's series above */
    _RTCPP_NODISCARD inline double
    _Rt_random_log_gamma(
        double _Value) noexcept
    {
        static constexpr double _Lanczos[] = {
            0.99999999999980993, 676.5203681218851, -1259.1392167224028, 771.32342877765313, -176.61502916214059,
            12.507343278686905, -0.13857109526572012, 9.9843695780195716e-6, 1.5056327351493116e-7,
        };
        const double _HalfLogTwoPi = 0.91893853320467274178;

        if (_Value >= 10.0)
        {
            const double _Inverse = 1.0 / _Value;
            const double _Square = _Inverse * _Inverse;
            const double _Series = _Inverse * (1.0 / 12 - _Square * (1.0 / 360 - _Square * (1.0 / 1260 - _Square / 1680)));

            return (_Value - 0.5) * ::log(_Value) - _Value + _HalfLogTwoPi + _Series;
        }

        const double _Shifted = _Value - 1.0;
        double _Sum = _Lanczos[0];
        for (int _Index = 1; _Index < 9; ++_Index)
            _Sum += _Lanczos[_Index] / (_Shifted + _Index);

        const double _Base = _Shifted + 7.5;
        return _HalfLogTwoPi + (_Shifted + 0.5) * ::log(_Base) - _Base + ::log(_Sum);
    }

    /* Uniform double in [0, 1) */
    template <class _Gen>
    _RTCPP_NODISCARD double
    _Rt_random_unit(
        _Gen &_Generator)
    {
        return std::generate_canonical<double, numeric_limits<double>::digits>(_Generator);
    }

    /* Uniform double in (0, 1) */
    template <class _Gen>
    _RTCPP_NODISCARD double
    _Rt_random_open_unit(
        _Gen &_Generator)
    {
        for (;;)
        {
            const double _Value = std::_Rt_random_unit(_Generator);

            if (_Value != 0.0)
                return _Value;
        }
    }

    /* Marsaglia's polar method: two independent standard normals per accepted pair */
    template <class _Gen>
    void
    _Rt_random_normal_pair(
        _Gen &_Generator,
        double &_First,
        double &_Second)
    {
        for (;;)
        {
            const double _X = 2.0 * std::_Rt_random_unit(_Generator) - 1.0;
            const double _Y = 2.0 * std::_Rt_random_unit(_Generator) - 1.0;
            const double _Radius = _X * _X + _Y * _Y;

            if (_Radius > 0.0 && _Radius < 1.0)
            {
                const double _Scale = ::sqrt(-2.0 * ::log(_Radius) / _Radius);

                _First = _X * _Scale;
                _Second = _Y * _Scale;
                return;
            }
        }
    }

    template <class _Gen>
    _RTCPP_NODISCARD double
    _Rt_random_standard_normal(
        _Gen &_Generator)
    {
        double _First;
        double _Second;

        std::_Rt_random_normal_pair(_Generator, _First, _Second);
        return _First;
    }

    /* Keeps the second value of each polar pair; part of the distribution state */
    struct _Rt_random_normal_cache
    {
        double _Value = 0.0;
        bool _Ready = false;

        template <class _Gen>
        double
        _Draw(
            _Gen &_Generator)
        {
            double _First;

            if (_Ready)
            {
                _Ready = false;
                return _Value;
            }
            std::_Rt_random_normal_pair(_Generator, _First, _Value);
            _Ready = true;
            return _First;
        }

        friend bool
        operator==(
            const _Rt_random_normal_cache &_Left,
            const _Rt_random_normal_cache &_Right) noexcept
        {
            return _Left._Ready == _Right._Ready && (!_Left._Ready || _Left._Value == _Right._Value);
        }

        template <class _Writer>
        void
        _Write(
            _Writer &_Output) const
        {
            _Output._Put(_Ready);
            if (_Ready)
                _Output._Put(_Value);
        }

        template <class _Reader>
        bool
        _Read(
            _Reader &_Input)
        {
            bool _ReadReady;
            double _ReadValue = 0.0;

            if (!_Input._Get(_ReadReady))
                return false;
            if (_ReadReady && !_Input._Get(_ReadValue))
                return false;
            _Ready = _ReadReady;
            _Value = _ReadValue;
            return true;
        }
    };

    /* Gamma(alpha, 1) by Marsaglia and Tsang, boosting alpha below 1 */
    template <class _Gen>
    _RTCPP_NODISCARD double
    _Rt_random_gamma(
        _Gen &_Generator,
        double _Alpha)
    {
        if (_Alpha < 1.0)
        {
            const double _Boost = ::pow(std::_Rt_random_open_unit(_Generator), 1.0 / _Alpha);
            return std::_Rt_random_gamma(_Generator, _Alpha + 1.0) * _Boost;
        }

        const double _Shape = _Alpha - 1.0 / 3.0;
        const double _Spread = 1.0 / ::sqrt(9.0 * _Shape);
        for (;;)
        {
            const double _Normal = std::_Rt_random_standard_normal(_Generator);
            double _Cube = 1.0 + _Spread * _Normal;

            if (_Cube <= 0.0)
                continue;
            _Cube = _Cube * _Cube * _Cube;

            const double _Uniform = std::_Rt_random_open_unit(_Generator);
            const double _Square = _Normal * _Normal;
            if (_Uniform < 1.0 - 0.0331 * _Square * _Square)
                return _Shape * _Cube;
            if (::log(_Uniform) < 0.5 * _Square + _Shape * (1.0 - _Cube + ::log(_Cube)))
                return _Shape * _Cube;
        }
    }

    /* Poisson count as a double: multiplication below a mean of 10, Hormann's PTRS above */
    template <class _Gen>
    _RTCPP_NODISCARD double
    _Rt_random_poisson(
        _Gen &_Generator,
        double _Mean)
    {
        if (!(_Mean > 0.0))
            return 0.0;

        if (_Mean < 10.0)
        {
            const double _Limit = ::exp(-_Mean);
            double _Product = std::_Rt_random_unit(_Generator);
            double _Count = 0.0;

            while (_Product > _Limit)
            {
                _Product *= std::_Rt_random_unit(_Generator);
                _Count += 1.0;
            }
            return _Count;
        }

        const double _Root = ::sqrt(_Mean);
        const double _LogMean = ::log(_Mean);
        const double _B = 0.931 + 2.53 * _Root;
        const double _A = -0.059 + 0.02483 * _B;
        const double _InverseAlpha = 1.1239 + 1.1328 / (_B - 3.4);
        const double _Accept = 0.9277 - 3.6224 / (_B - 2.0);

        for (;;)
        {
            const double _U = std::_Rt_random_unit(_Generator) - 0.5;
            const double _V = std::_Rt_random_open_unit(_Generator);
            const double _Distance = 0.5 - (_U < 0 ? -_U : _U);
            const double _Count = ::floor((2.0 * _A / _Distance + _B) * _U + _Mean + 0.43);

            if (_Distance >= 0.07 && _V <= _Accept)
                return _Count;
            if (_Count < 0.0 || (_Distance < 0.013 && _V > _Distance))
                continue;
            if (::log(_V) + ::log(_InverseAlpha) - ::log(_A / (_Distance * _Distance) + _B) <=
                -_Mean + _Count * _LogMean - std::_Rt_random_log_gamma(_Count + 1.0))
                return _Count;
        }
    }

    /* log(k!) minus its Stirling approximation, which BTRD needs exactly near zero */
    _RTCPP_NODISCARD inline double
    _Rt_random_stirling_tail(
        long long _K) noexcept
    {
        static constexpr double _Table[] = {
            0.08106146679532726, 0.04134069595540929, 0.02767792568499834, 0.02079067210376509, 0.01664469118982119,
            0.01387612882307075, 0.01189670994589177, 0.01041126526197209, 0.009255462182712733, 0.008330563433362871,
        };

        if (_K < 10)
            return _Table[_K];

        const double _Next = static_cast<double>(_K) + 1.0;
        const double _Square = _Next * _Next;
        return (1.0 / 12 - (1.0 / 360 - 1.0 / 1260 / _Square) / _Square) / _Next;
    }

    /* Binomial count: inversion for small means, Hormann's BTRD otherwise; p is folded to at most 1/2 */
    template <class _Gen>
    _RTCPP_NODISCARD long long
    _Rt_random_binomial(
        _Gen &_Generator,
        long long _Trials,
        double _Chance)
    {
        if (_Trials <= 0 || _Chance <= 0.0)
            return 0;
        if (_Chance >= 1.0)
            return _Trials;

        const bool _Folded = _Chance > 0.5;
        const double _P = _Folded ? 1.0 - _Chance : _Chance;
        const double _Q = 1.0 - _P;
        const double _N = static_cast<double>(_Trials);
        long long _Result;

        if (_N * _P < 10.0)
        {
            const double _Ratio = _P / _Q;
            const double _Scaled = (_N + 1.0) * _Ratio;
            const double _Start = ::exp(_N * std::_Rt_random_log1p(-_P));

            for (;;)
            {
                double _Uniform = std::_Rt_random_unit(_Generator);
                double _Mass = _Start;
                long long _Count = 0;

                while (_Uniform > _Mass && _Count <= _Trials)
                {
                    _Uniform -= _Mass;
                    ++_Count;
                    _Mass *= _Scaled / static_cast<double>(_Count) - _Ratio;
                }
                if (_Count <= _Trials)
                {
                    _Result = _Count;
                    break;
                }
            }
        }
        else
        {
            const long long _Mode = static_cast<long long>(::floor((_N + 1.0) * _P));
            const double _M = static_cast<double>(_Mode);
            const double _R = _P / _Q;
            const double _NR = (_N + 1.0) * _R;
            const double _NPQ = _N * _P * _Q;
            const double _RootNPQ = ::sqrt(_NPQ);
            const double _B = 1.15 + 2.53 * _RootNPQ;
            const double _A = -0.0873 + 0.0248 * _B + 0.01 * _P;
            const double _C = _N * _P + 0.5;
            const double _Alpha = (2.83 + 5.1 / _B) * _RootNPQ;
            const double _VR = 0.92 - 4.2 / _B;
            const double _URVR = 0.86 * _VR;

            for (;;)
            {
                double _V = std::_Rt_random_unit(_Generator);
                double _U;

                if (_V <= _URVR)
                {
                    _U = _V / _VR - 0.43;
                    _Result = static_cast<long long>(::floor((2.0 * _A / (0.5 - (_U < 0 ? -_U : _U)) + _B) * _U + _C));
                    break;
                }

                if (_V >= _VR)
                {
                    _U = std::_Rt_random_unit(_Generator) - 0.5;
                }
                else
                {
                    _U = _V / _VR - 0.93;
                    _U = (_U < 0 ? -0.5 : 0.5) - _U;
                    _V = std::_Rt_random_unit(_Generator) * _VR;
                }

                const double _Distance = 0.5 - (_U < 0 ? -_U : _U);
                const double _Candidate = ::floor((2.0 * _A / _Distance + _B) * _U + _C);
                if (_Candidate < 0.0 || _Candidate > _N)
                    continue;

                const long long _K = static_cast<long long>(_Candidate);
                const long long _Gap = _K > _Mode ? _K - _Mode : _Mode - _K;
                _V = _V * _Alpha / (_A / (_Distance * _Distance) + _B);

                if (_Gap <= 15)
                {
                    /* Ratio of probabilities by recursion from the mode */
                    double _Ratio = 1.0;

                    if (_Mode < _K)
                    {
                        for (long long _Index = _Mode + 1; _Index <= _K; ++_Index)
                            _Ratio *= _NR / static_cast<double>(_Index) - _R;
                    }
                    else if (_Mode > _K)
                    {
                        for (long long _Index = _K + 1; _Index <= _Mode; ++_Index)
                            _V *= _NR / static_cast<double>(_Index) - _R;
                    }
                    if (_V <= _Ratio)
                    {
                        _Result = _K;
                        break;
                    }
                    continue;
                }

                /* Squeeze, then the exact log ratio */
                const double _Km = static_cast<double>(_Gap);
                const double _LogV = ::log(_V);
                const double _Rho = (_Km / _NPQ) * (((_Km / 3.0 + 0.625) * _Km + 1.0 / 6.0) / _NPQ + 0.5);
                const double _T = -_Km * _Km / (2.0 * _NPQ);

                if (_LogV < _T - _Rho)
                {
                    _Result = _K;
                    break;
                }
                if (_LogV > _T + _Rho)
                    continue;

                const double _NM = _N - _M + 1.0;
                const double _H = (_M + 0.5) * ::log((_M + 1.0) / (_R * _NM)) + std::_Rt_random_stirling_tail(_Mode) +
                                  std::_Rt_random_stirling_tail(_Trials - _Mode);
                const double _Kd = static_cast<double>(_K);
                const double _NK = _N - _Kd + 1.0;

                if (_LogV <= _H + (_N + 1.0) * ::log(_NM / _NK) + (_Kd + 0.5) * ::log(_NK * _R / (_Kd + 1.0)) -
                                 std::_Rt_random_stirling_tail(_K) - std::_Rt_random_stirling_tail(_Trials - _K))
                {
                    _Result = _K;
                    break;
                }
            }
        }
        return _Folded ? _Trials - _Result : _Result;
    }

    /* Converts a nonnegative count to the result type, saturating at its maximum */
    template <class _Int>
    _RTCPP_NODISCARD _Int
    _Rt_random_saturate(
        double _Value) noexcept
    {
        if (_Value >= static_cast<double>(numeric_limits<_Int>::max()))
            return numeric_limits<_Int>::max();
        return static_cast<_Int>(_Value);
    }

    template <class _Int, class _Gen>
    _RTCPP_NODISCARD _Int
    _Rt_random_uniform_int(
        _Gen &_Generator,
        _Int _Low,
        _Int _High)
    {
        using _Unsigned = make_unsigned_t<_Int>;
        const unsigned long long _Range = static_cast<unsigned long long>(static_cast<_Unsigned>(static_cast<_Unsigned>(_High) - static_cast<_Unsigned>(_Low)));
        unsigned long long _Offset;

        if (_Range == ~0ULL)
            _Offset = std::_Rt_uniform_below(_Generator, 1ULL << 32) << 32 | std::_Rt_uniform_below(_Generator, 1ULL << 32);
        else
            _Offset = std::_Rt_uniform_below(_Generator, _Range + 1);
        return static_cast<_Int>(static_cast<_Unsigned>(static_cast<_Unsigned>(_Low) + static_cast<_Unsigned>(_Offset)));
    }

    template <class _Real, class _Gen>
    _RTCPP_NODISCARD _Real
    _Rt_random_uniform_real(
        _Gen &_Generator,
        _Real _Low,
        _Real _High)
    {
        for (;;)
        {
            const _Real _Unit = std::generate_canonical<_Real, numeric_limits<_Real>::digits>(_Generator);
            const _Real _Value = _Low + (_High - _Low) * _Unit;

            /* Rounding may land on the excluded upper bound */
            if (_Value < _High || !(_Low < _High))
                return _Value;
        }
    }

    /* uniform_int_distribution */

    template <class _Int = int>
    class uniform_int_distribution
    {
        static_assert(_Rt_random_int_type<_Int>, "uniform_int_distribution needs a standard integer type");

    public:
        using result_type = _Int;

        class param_type
        {
        public:
            using distribution_type = uniform_int_distribution;

            param_type() : param_type(0)
            {
            }

            explicit param_type(
                _Int _NewA,
                _Int _NewB = numeric_limits<_Int>::max()) :
                _A(_NewA), _B(_NewB)
            {
                _RTCPP_ASSERT(_NewA <= _NewB, "uniform_int_distribution parameters out of range");
            }

            _Int a() const { return _A; }
            _Int b() const { return _B; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._A == _Right._A && _Left._B == _Right._B;
            }

        private:
            _Int _A;
            _Int _B;
        };

        uniform_int_distribution() : uniform_int_distribution(0)
        {
        }

        explicit uniform_int_distribution(
            _Int _NewA,
            _Int _NewB = numeric_limits<_Int>::max()) :
            _Parm(_NewA, _NewB)
        {
        }

        explicit uniform_int_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return std::_Rt_random_uniform_int<_Int>(_Generator, _Values.a(), _Values.b());
        }

        _Int a() const { return _Parm.a(); }
        _Int b() const { return _Parm.b(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return _Parm.a(); }
        result_type max() const { return _Parm.b(); }

        friend bool
        operator==(
            const uniform_int_distribution &_Left,
            const uniform_int_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const uniform_int_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.a());
            _Writer._Put(_Self._Parm.b());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            uniform_int_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Int _ReadA;
            _Int _ReadB;

            if (_Reader._Get(_ReadA) && _Reader._Get(_ReadB))
            {
                _Self._Parm = param_type(_ReadA, _ReadB);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* uniform_real_distribution */

    template <class _Real = double>
    class uniform_real_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "uniform_real_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = uniform_real_distribution;

            param_type() : param_type(_Real(0.0))
            {
            }

            explicit param_type(
                _Real _NewA,
                _Real _NewB = _Real(1.0)) :
                _A(_NewA), _B(_NewB)
            {
                _RTCPP_ASSERT(_NewA <= _NewB && _NewB - _NewA <= numeric_limits<_Real>::max(), "uniform_real_distribution parameters out of range");
            }

            _Real a() const { return _A; }
            _Real b() const { return _B; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._A == _Right._A && _Left._B == _Right._B;
            }

        private:
            _Real _A;
            _Real _B;
        };

        uniform_real_distribution() : uniform_real_distribution(_Real(0.0))
        {
        }

        explicit uniform_real_distribution(
            _Real _NewA,
            _Real _NewB = _Real(1.0)) :
            _Parm(_NewA, _NewB)
        {
        }

        explicit uniform_real_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return std::_Rt_random_uniform_real<_Real>(_Generator, _Values.a(), _Values.b());
        }

        _Real a() const { return _Parm.a(); }
        _Real b() const { return _Parm.b(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return _Parm.a(); }
        result_type max() const { return _Parm.b(); }

        friend bool
        operator==(
            const uniform_real_distribution &_Left,
            const uniform_real_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const uniform_real_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.a());
            _Writer._Put(_Self._Parm.b());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            uniform_real_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadA;
            _Real _ReadB;

            if (_Reader._Get(_ReadA) && _Reader._Get(_ReadB))
            {
                _Self._Parm = param_type(_ReadA, _ReadB);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* bernoulli_distribution */

    class bernoulli_distribution
    {
    public:
        using result_type = bool;

        class param_type
        {
        public:
            using distribution_type = bernoulli_distribution;

            param_type() : param_type(0.5)
            {
            }

            explicit param_type(
                double _NewP) :
                _P(_NewP)
            {
                _RTCPP_ASSERT(_NewP >= 0.0 && _NewP <= 1.0, "bernoulli_distribution parameters out of range");
            }

            double p() const { return _P; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._P == _Right._P;
            }

        private:
            double _P;
        };

        bernoulli_distribution() : bernoulli_distribution(0.5)
        {
        }

        explicit bernoulli_distribution(
            double _NewP) :
            _Parm(_NewP)
        {
        }

        explicit bernoulli_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return std::_Rt_random_unit(_Generator) < _Values.p();
        }

        double p() const { return _Parm.p(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return false; }
        result_type max() const { return true; }

        friend bool
        operator==(
            const bernoulli_distribution &_Left,
            const bernoulli_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const bernoulli_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.p());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            bernoulli_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            double _ReadP;

            if (_Reader._Get(_ReadP))
            {
                _Self._Parm = param_type(_ReadP);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* binomial_distribution */

    template <class _Int = int>
    class binomial_distribution
    {
        static_assert(_Rt_random_int_type<_Int>, "binomial_distribution needs a standard integer type");

    public:
        using result_type = _Int;

        class param_type
        {
        public:
            using distribution_type = binomial_distribution;

            param_type() : param_type(1)
            {
            }

            explicit param_type(
                _Int _NewT,
                double _NewP = 0.5) :
                _T(_NewT), _P(_NewP)
            {
                _RTCPP_ASSERT(_NewT >= 0 && _NewP >= 0.0 && _NewP <= 1.0, "binomial_distribution parameters out of range");
            }

            _Int t() const { return _T; }
            double p() const { return _P; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._T == _Right._T && _Left._P == _Right._P;
            }

        private:
            _Int _T;
            double _P;
        };

        binomial_distribution() : binomial_distribution(1)
        {
        }

        explicit binomial_distribution(
            _Int _NewT,
            double _NewP = 0.5) :
            _Parm(_NewT, _NewP)
        {
        }

        explicit binomial_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return static_cast<result_type>(std::_Rt_random_binomial(_Generator, static_cast<long long>(_Values.t()), _Values.p()));
        }

        _Int t() const { return _Parm.t(); }
        double p() const { return _Parm.p(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return _Parm.t(); }

        friend bool
        operator==(
            const binomial_distribution &_Left,
            const binomial_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const binomial_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.t());
            _Writer._Put(_Self._Parm.p());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            binomial_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Int _ReadT;
            double _ReadP;

            if (_Reader._Get(_ReadT) && _Reader._Get(_ReadP))
            {
                _Self._Parm = param_type(_ReadT, _ReadP);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* geometric_distribution */

    template <class _Int = int>
    class geometric_distribution
    {
        static_assert(_Rt_random_int_type<_Int>, "geometric_distribution needs a standard integer type");

    public:
        using result_type = _Int;

        class param_type
        {
        public:
            using distribution_type = geometric_distribution;

            param_type() : param_type(0.5)
            {
            }

            explicit param_type(
                double _NewP) :
                _P(_NewP)
            {
                _RTCPP_ASSERT(_NewP > 0.0 && _NewP <= 1.0, "geometric_distribution parameters out of range");
            }

            double p() const { return _P; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._P == _Right._P;
            }

        private:
            double _P;
        };

        geometric_distribution() : geometric_distribution(0.5)
        {
        }

        explicit geometric_distribution(
            double _NewP) :
            _Parm(_NewP)
        {
        }

        explicit geometric_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            if (_Values.p() >= 1.0)
                return 0;

            /* Inversion: floor(log(U) / log(1 - p)) with U in (0, 1] */
            const double _Uniform = 1.0 - std::_Rt_random_unit(_Generator);
            return std::_Rt_random_saturate<_Int>(::floor(::log(_Uniform) / std::_Rt_random_log1p(-_Values.p())));
        }

        double p() const { return _Parm.p(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const geometric_distribution &_Left,
            const geometric_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const geometric_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.p());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            geometric_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            double _ReadP;

            if (_Reader._Get(_ReadP))
            {
                _Self._Parm = param_type(_ReadP);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* negative_binomial_distribution */

    template <class _Int = int>
    class negative_binomial_distribution
    {
        static_assert(_Rt_random_int_type<_Int>, "negative_binomial_distribution needs a standard integer type");

    public:
        using result_type = _Int;

        class param_type
        {
        public:
            using distribution_type = negative_binomial_distribution;

            param_type() : param_type(1)
            {
            }

            explicit param_type(
                _Int _NewK,
                double _NewP = 0.5) :
                _K(_NewK), _P(_NewP)
            {
                _RTCPP_ASSERT(_NewK > 0 && _NewP > 0.0 && _NewP <= 1.0, "negative_binomial_distribution parameters out of range");
            }

            _Int k() const { return _K; }
            double p() const { return _P; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._K == _Right._K && _Left._P == _Right._P;
            }

        private:
            _Int _K;
            double _P;
        };

        negative_binomial_distribution() : negative_binomial_distribution(1)
        {
        }

        explicit negative_binomial_distribution(
            _Int _NewK,
            double _NewP = 0.5) :
            _Parm(_NewK, _NewP)
        {
        }

        explicit negative_binomial_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            if (_Values.p() >= 1.0)
                return 0;

            /* A Poisson count whose mean is gamma distributed */
            const double _Mean = std::_Rt_random_gamma(_Generator, static_cast<double>(_Values.k())) * (1.0 - _Values.p()) / _Values.p();
            return std::_Rt_random_saturate<_Int>(std::_Rt_random_poisson(_Generator, _Mean));
        }

        _Int k() const { return _Parm.k(); }
        double p() const { return _Parm.p(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const negative_binomial_distribution &_Left,
            const negative_binomial_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const negative_binomial_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.k());
            _Writer._Put(_Self._Parm.p());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            negative_binomial_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Int _ReadK;
            double _ReadP;

            if (_Reader._Get(_ReadK) && _Reader._Get(_ReadP))
            {
                _Self._Parm = param_type(_ReadK, _ReadP);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* poisson_distribution */

    template <class _Int = int>
    class poisson_distribution
    {
        static_assert(_Rt_random_int_type<_Int>, "poisson_distribution needs a standard integer type");

    public:
        using result_type = _Int;

        class param_type
        {
        public:
            using distribution_type = poisson_distribution;

            param_type() : param_type(1.0)
            {
            }

            explicit param_type(
                double _NewMean) :
                _Mean(_NewMean)
            {
                _RTCPP_ASSERT(_NewMean > 0.0, "poisson_distribution parameters out of range");
            }

            double mean() const { return _Mean; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._Mean == _Right._Mean;
            }

        private:
            double _Mean;
        };

        poisson_distribution() : poisson_distribution(1.0)
        {
        }

        explicit poisson_distribution(
            double _NewMean) :
            _Parm(_NewMean)
        {
        }

        explicit poisson_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return std::_Rt_random_saturate<_Int>(std::_Rt_random_poisson(_Generator, _Values.mean()));
        }

        double mean() const { return _Parm.mean(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const poisson_distribution &_Left,
            const poisson_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const poisson_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.mean());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            poisson_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            double _ReadMean;

            if (_Reader._Get(_ReadMean))
            {
                _Self._Parm = param_type(_ReadMean);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* exponential_distribution */

    template <class _Real = double>
    class exponential_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "exponential_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = exponential_distribution;

            param_type() : param_type(_Real(1.0))
            {
            }

            explicit param_type(
                _Real _NewLambda) :
                _Lambda(_NewLambda)
            {
                _RTCPP_ASSERT(_NewLambda > 0, "exponential_distribution parameters out of range");
            }

            _Real lambda() const { return _Lambda; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._Lambda == _Right._Lambda;
            }

        private:
            _Real _Lambda;
        };

        exponential_distribution() : exponential_distribution(_Real(1.0))
        {
        }

        explicit exponential_distribution(
            _Real _NewLambda) :
            _Parm(_NewLambda)
        {
        }

        explicit exponential_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return static_cast<_Real>(-::log(1.0 - std::_Rt_random_unit(_Generator)) / static_cast<double>(_Values.lambda()));
        }

        _Real lambda() const { return _Parm.lambda(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const exponential_distribution &_Left,
            const exponential_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const exponential_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.lambda());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            exponential_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadLambda;

            if (_Reader._Get(_ReadLambda))
            {
                _Self._Parm = param_type(_ReadLambda);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* gamma_distribution */

    template <class _Real = double>
    class gamma_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "gamma_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = gamma_distribution;

            param_type() : param_type(_Real(1.0))
            {
            }

            explicit param_type(
                _Real _NewAlpha,
                _Real _NewBeta = _Real(1.0)) :
                _Alpha(_NewAlpha), _Beta(_NewBeta)
            {
                _RTCPP_ASSERT(_NewAlpha > 0 && _NewBeta > 0, "gamma_distribution parameters out of range");
            }

            _Real alpha() const { return _Alpha; }
            _Real beta() const { return _Beta; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._Alpha == _Right._Alpha && _Left._Beta == _Right._Beta;
            }

        private:
            _Real _Alpha;
            _Real _Beta;
        };

        gamma_distribution() : gamma_distribution(_Real(1.0))
        {
        }

        explicit gamma_distribution(
            _Real _NewAlpha,
            _Real _NewBeta = _Real(1.0)) :
            _Parm(_NewAlpha, _NewBeta)
        {
        }

        explicit gamma_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return static_cast<_Real>(std::_Rt_random_gamma(_Generator, static_cast<double>(_Values.alpha())) * static_cast<double>(_Values.beta()));
        }

        _Real alpha() const { return _Parm.alpha(); }
        _Real beta() const { return _Parm.beta(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const gamma_distribution &_Left,
            const gamma_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const gamma_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.alpha());
            _Writer._Put(_Self._Parm.beta());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            gamma_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadAlpha;
            _Real _ReadBeta;

            if (_Reader._Get(_ReadAlpha) && _Reader._Get(_ReadBeta))
            {
                _Self._Parm = param_type(_ReadAlpha, _ReadBeta);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* weibull_distribution */

    template <class _Real = double>
    class weibull_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "weibull_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = weibull_distribution;

            param_type() : param_type(_Real(1.0))
            {
            }

            explicit param_type(
                _Real _NewA,
                _Real _NewB = _Real(1.0)) :
                _A(_NewA), _B(_NewB)
            {
                _RTCPP_ASSERT(_NewA > 0 && _NewB > 0, "weibull_distribution parameters out of range");
            }

            _Real a() const { return _A; }
            _Real b() const { return _B; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._A == _Right._A && _Left._B == _Right._B;
            }

        private:
            _Real _A;
            _Real _B;
        };

        weibull_distribution() : weibull_distribution(_Real(1.0))
        {
        }

        explicit weibull_distribution(
            _Real _NewA,
            _Real _NewB = _Real(1.0)) :
            _Parm(_NewA, _NewB)
        {
        }

        explicit weibull_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            const double _Scale = -::log(1.0 - std::_Rt_random_unit(_Generator));
            return static_cast<_Real>(static_cast<double>(_Values.b()) * ::pow(_Scale, 1.0 / static_cast<double>(_Values.a())));
        }

        _Real a() const { return _Parm.a(); }
        _Real b() const { return _Parm.b(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const weibull_distribution &_Left,
            const weibull_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const weibull_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.a());
            _Writer._Put(_Self._Parm.b());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            weibull_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadA;
            _Real _ReadB;

            if (_Reader._Get(_ReadA) && _Reader._Get(_ReadB))
            {
                _Self._Parm = param_type(_ReadA, _ReadB);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* extreme_value_distribution */

    template <class _Real = double>
    class extreme_value_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "extreme_value_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = extreme_value_distribution;

            param_type() : param_type(_Real(0.0))
            {
            }

            explicit param_type(
                _Real _NewA,
                _Real _NewB = _Real(1.0)) :
                _A(_NewA), _B(_NewB)
            {
                _RTCPP_ASSERT(_NewB > 0, "extreme_value_distribution parameters out of range");
            }

            _Real a() const { return _A; }
            _Real b() const { return _B; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._A == _Right._A && _Left._B == _Right._B;
            }

        private:
            _Real _A;
            _Real _B;
        };

        extreme_value_distribution() : extreme_value_distribution(_Real(0.0))
        {
        }

        explicit extreme_value_distribution(
            _Real _NewA,
            _Real _NewB = _Real(1.0)) :
            _Parm(_NewA, _NewB)
        {
        }

        explicit extreme_value_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            const double _Uniform = std::_Rt_random_open_unit(_Generator);
            return static_cast<_Real>(static_cast<double>(_Values.a()) - static_cast<double>(_Values.b()) * ::log(-::log(_Uniform)));
        }

        _Real a() const { return _Parm.a(); }
        _Real b() const { return _Parm.b(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return numeric_limits<result_type>::lowest(); }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const extreme_value_distribution &_Left,
            const extreme_value_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const extreme_value_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.a());
            _Writer._Put(_Self._Parm.b());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            extreme_value_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadA;
            _Real _ReadB;

            if (_Reader._Get(_ReadA) && _Reader._Get(_ReadB))
            {
                _Self._Parm = param_type(_ReadA, _ReadB);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* normal_distribution */

    template <class _Real = double>
    class normal_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "normal_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = normal_distribution;

            param_type() : param_type(_Real(0.0))
            {
            }

            explicit param_type(
                _Real _NewMean,
                _Real _NewStddev = _Real(1.0)) :
                _Mean(_NewMean), _Stddev(_NewStddev)
            {
                _RTCPP_ASSERT(_NewStddev > 0, "normal_distribution parameters out of range");
            }

            _Real mean() const { return _Mean; }
            _Real stddev() const { return _Stddev; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._Mean == _Right._Mean && _Left._Stddev == _Right._Stddev;
            }

        private:
            _Real _Mean;
            _Real _Stddev;
        };

        normal_distribution() : normal_distribution(_Real(0.0))
        {
        }

        explicit normal_distribution(
            _Real _NewMean,
            _Real _NewStddev = _Real(1.0)) :
            _Parm(_NewMean, _NewStddev)
        {
        }

        explicit normal_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() { _Cache = _Rt_random_normal_cache(); }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return static_cast<_Real>(static_cast<double>(_Values.mean()) + static_cast<double>(_Values.stddev()) * _Cache._Draw(_Generator));
        }

        _Real mean() const { return _Parm.mean(); }
        _Real stddev() const { return _Parm.stddev(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return numeric_limits<result_type>::lowest(); }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const normal_distribution &_Left,
            const normal_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm && _Left._Cache == _Right._Cache;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const normal_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.mean());
            _Writer._Put(_Self._Parm.stddev());
            _Self._Cache._Write(_Writer);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            normal_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadMean;
            _Real _ReadStddev;
            _Rt_random_normal_cache _ReadCache;

            if (_Reader._Get(_ReadMean) && _Reader._Get(_ReadStddev) && _ReadCache._Read(_Reader))
            {
                _Self._Parm = param_type(_ReadMean, _ReadStddev);
                _Self._Cache = _ReadCache;
            }
            return _Stream;
        }

    private:
        param_type _Parm;
        _Rt_random_normal_cache _Cache;
    };

    /* lognormal_distribution */

    template <class _Real = double>
    class lognormal_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "lognormal_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = lognormal_distribution;

            param_type() : param_type(_Real(0.0))
            {
            }

            explicit param_type(
                _Real _NewM,
                _Real _NewS = _Real(1.0)) :
                _M(_NewM), _S(_NewS)
            {
                _RTCPP_ASSERT(_NewS > 0, "lognormal_distribution parameters out of range");
            }

            _Real m() const { return _M; }
            _Real s() const { return _S; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._M == _Right._M && _Left._S == _Right._S;
            }

        private:
            _Real _M;
            _Real _S;
        };

        lognormal_distribution() : lognormal_distribution(_Real(0.0))
        {
        }

        explicit lognormal_distribution(
            _Real _NewM,
            _Real _NewS = _Real(1.0)) :
            _Parm(_NewM, _NewS)
        {
        }

        explicit lognormal_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() { _Cache = _Rt_random_normal_cache(); }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return static_cast<_Real>(::exp(static_cast<double>(_Values.m()) + static_cast<double>(_Values.s()) * _Cache._Draw(_Generator)));
        }

        _Real m() const { return _Parm.m(); }
        _Real s() const { return _Parm.s(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const lognormal_distribution &_Left,
            const lognormal_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm && _Left._Cache == _Right._Cache;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const lognormal_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.m());
            _Writer._Put(_Self._Parm.s());
            _Self._Cache._Write(_Writer);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            lognormal_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadM;
            _Real _ReadS;
            _Rt_random_normal_cache _ReadCache;

            if (_Reader._Get(_ReadM) && _Reader._Get(_ReadS) && _ReadCache._Read(_Reader))
            {
                _Self._Parm = param_type(_ReadM, _ReadS);
                _Self._Cache = _ReadCache;
            }
            return _Stream;
        }

    private:
        param_type _Parm;
        _Rt_random_normal_cache _Cache;
    };

    /* chi_squared_distribution */

    template <class _Real = double>
    class chi_squared_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "chi_squared_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = chi_squared_distribution;

            param_type() : param_type(_Real(1.0))
            {
            }

            explicit param_type(
                _Real _NewN) :
                _N(_NewN)
            {
                _RTCPP_ASSERT(_NewN > 0, "chi_squared_distribution parameters out of range");
            }

            _Real n() const { return _N; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._N == _Right._N;
            }

        private:
            _Real _N;
        };

        chi_squared_distribution() : chi_squared_distribution(_Real(1.0))
        {
        }

        explicit chi_squared_distribution(
            _Real _NewN) :
            _Parm(_NewN)
        {
        }

        explicit chi_squared_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            return static_cast<_Real>(2.0 * std::_Rt_random_gamma(_Generator, static_cast<double>(_Values.n()) / 2.0));
        }

        _Real n() const { return _Parm.n(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const chi_squared_distribution &_Left,
            const chi_squared_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const chi_squared_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.n());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            chi_squared_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadN;

            if (_Reader._Get(_ReadN))
            {
                _Self._Parm = param_type(_ReadN);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* cauchy_distribution */

    template <class _Real = double>
    class cauchy_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "cauchy_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = cauchy_distribution;

            param_type() : param_type(_Real(0.0))
            {
            }

            explicit param_type(
                _Real _NewA,
                _Real _NewB = _Real(1.0)) :
                _A(_NewA), _B(_NewB)
            {
                _RTCPP_ASSERT(_NewB > 0, "cauchy_distribution parameters out of range");
            }

            _Real a() const { return _A; }
            _Real b() const { return _B; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._A == _Right._A && _Left._B == _Right._B;
            }

        private:
            _Real _A;
            _Real _B;
        };

        cauchy_distribution() : cauchy_distribution(_Real(0.0))
        {
        }

        explicit cauchy_distribution(
            _Real _NewA,
            _Real _NewB = _Real(1.0)) :
            _Parm(_NewA, _NewB)
        {
        }

        explicit cauchy_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            const double _Angle = _Rt_random_pi * (std::_Rt_random_unit(_Generator) - 0.5);
            return static_cast<_Real>(static_cast<double>(_Values.a()) + static_cast<double>(_Values.b()) * ::tan(_Angle));
        }

        _Real a() const { return _Parm.a(); }
        _Real b() const { return _Parm.b(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return numeric_limits<result_type>::lowest(); }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const cauchy_distribution &_Left,
            const cauchy_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const cauchy_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.a());
            _Writer._Put(_Self._Parm.b());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            cauchy_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadA;
            _Real _ReadB;

            if (_Reader._Get(_ReadA) && _Reader._Get(_ReadB))
            {
                _Self._Parm = param_type(_ReadA, _ReadB);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* fisher_f_distribution */

    template <class _Real = double>
    class fisher_f_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "fisher_f_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = fisher_f_distribution;

            param_type() : param_type(_Real(1.0))
            {
            }

            explicit param_type(
                _Real _NewM,
                _Real _NewN = _Real(1.0)) :
                _M(_NewM), _N(_NewN)
            {
                _RTCPP_ASSERT(_NewM > 0 && _NewN > 0, "fisher_f_distribution parameters out of range");
            }

            _Real m() const { return _M; }
            _Real n() const { return _N; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._M == _Right._M && _Left._N == _Right._N;
            }

        private:
            _Real _M;
            _Real _N;
        };

        fisher_f_distribution() : fisher_f_distribution(_Real(1.0))
        {
        }

        explicit fisher_f_distribution(
            _Real _NewM,
            _Real _NewN = _Real(1.0)) :
            _Parm(_NewM, _NewN)
        {
        }

        explicit fisher_f_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            const double _M = static_cast<double>(_Values.m());
            const double _N = static_cast<double>(_Values.n());
            const double _Upper = std::_Rt_random_gamma(_Generator, _M / 2.0);
            const double _Lower = std::_Rt_random_gamma(_Generator, _N / 2.0);

            return static_cast<_Real>((_Upper * _N) / (_Lower * _M));
        }

        _Real m() const { return _Parm.m(); }
        _Real n() const { return _Parm.n(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const fisher_f_distribution &_Left,
            const fisher_f_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const fisher_f_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.m());
            _Writer._Put(_Self._Parm.n());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            fisher_f_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadM;
            _Real _ReadN;

            if (_Reader._Get(_ReadM) && _Reader._Get(_ReadN))
            {
                _Self._Parm = param_type(_ReadM, _ReadN);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };

    /* student_t_distribution */

    template <class _Real = double>
    class student_t_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "student_t_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = student_t_distribution;

            param_type() : param_type(_Real(1.0))
            {
            }

            explicit param_type(
                _Real _NewN) :
                _N(_NewN)
            {
                _RTCPP_ASSERT(_NewN > 0, "student_t_distribution parameters out of range");
            }

            _Real n() const { return _N; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._N == _Right._N;
            }

        private:
            _Real _N;
        };

        student_t_distribution() : student_t_distribution(_Real(1.0))
        {
        }

        explicit student_t_distribution(
            _Real _NewN) :
            _Parm(_NewN)
        {
        }

        explicit student_t_distribution(
            const param_type &_Value) :
            _Parm(_Value)
        {
        }

        void reset() {}

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator)
        {
            return (*this)(_Generator, _Parm);
        }

        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            const double _N = static_cast<double>(_Values.n());
            const double _Normal = std::_Rt_random_standard_normal(_Generator);
            const double _Chi = 2.0 * std::_Rt_random_gamma(_Generator, _N / 2.0);

            return static_cast<_Real>(_Normal / ::sqrt(_Chi / _N));
        }

        _Real n() const { return _Parm.n(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return numeric_limits<result_type>::lowest(); }
        result_type max() const { return numeric_limits<result_type>::max(); }

        friend bool
        operator==(
            const student_t_distribution &_Left,
            const student_t_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const student_t_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Self._Parm.n());
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            student_t_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _Real _ReadN;

            if (_Reader._Get(_ReadN))
            {
                _Self._Parm = param_type(_ReadN);
            }
            return _Stream;
        }

    private:
        param_type _Parm;
    };
}

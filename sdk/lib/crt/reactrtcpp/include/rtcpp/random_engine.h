/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Random number engines, adaptors, seed_seq, random_device and generate_canonical
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/random_bits.h>
#include <charconv>
#include <cstdint>
#include <initializer_list>
#include <iosfwd>
#include <iterator>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

namespace std
{
    /* 64 x 64 bit product split into halves */
    _RTCPP_NODISCARD constexpr unsigned long long
    _Rt_random_mul_wide(
        unsigned long long _Left,
        unsigned long long _Right,
        unsigned long long &_High) noexcept
    {
        const unsigned long long _LeftLow = _Left & 0xFFFFFFFFULL;
        const unsigned long long _LeftHigh = _Left >> 32;
        const unsigned long long _RightLow = _Right & 0xFFFFFFFFULL;
        const unsigned long long _RightHigh = _Right >> 32;
        const unsigned long long _LowLow = _LeftLow * _RightLow;
        const unsigned long long _HighLow = _LeftHigh * _RightLow;
        const unsigned long long _LowHigh = _LeftLow * _RightHigh;
        const unsigned long long _Middle = (_LowLow >> 32) + (_HighLow & 0xFFFFFFFFULL) + (_LowHigh & 0xFFFFFFFFULL);

        _High = _LeftHigh * _RightHigh + (_HighLow >> 32) + (_LowHigh >> 32) + (_Middle >> 32);
        return (_Middle << 32) | (_LowLow & 0xFFFFFFFFULL);
    }

    /* Divides the 128 bit value _High:_Low by _Divisor bit by bit; the quotient keeps its low 64 bits */
    _RTCPP_NODISCARD constexpr unsigned long long
    _Rt_random_div_wide(
        unsigned long long _High,
        unsigned long long _Low,
        unsigned long long _Divisor,
        unsigned long long &_Quotient) noexcept
    {
        unsigned long long _Remainder = 0;

        _Quotient = 0;
        for (int _Bit = 127; _Bit >= 0; --_Bit)
        {
            const unsigned long long _Next = _Bit >= 64 ? (_High >> (_Bit - 64)) & 1 : (_Low >> _Bit) & 1;
            const bool _Carry = (_Remainder >> 63) != 0;

            _Remainder = (_Remainder << 1) | _Next;
            _Quotient <<= 1;
            if (_Carry || _Remainder >= _Divisor)
            {
                _Remainder -= _Divisor;
                _Quotient |= 1;
            }
        }
        return _Remainder;
    }

    /* Mask of the low _Bits bits of _Ty */
    template <class _Ty>
    _RTCPP_NODISCARD constexpr _Ty
    _Rt_random_low_mask(
        size_t _Bits) noexcept
    {
        if (_Bits >= static_cast<size_t>(numeric_limits<_Ty>::digits))
            return static_cast<_Ty>(~static_cast<_Ty>(0));
        return static_cast<_Ty>((static_cast<_Ty>(1) << _Bits) - 1u);
    }

    /* Writes state as decimal integers and shortest round trip floating values, separated by spaces */
    template <class _Elem, class _Traits>
    class _Rt_random_writer
    {
        using _Ios = basic_ios<_Elem, _Traits>;

    public:
        explicit _Rt_random_writer(
            basic_ostream<_Elem, _Traits> &_Target,
            bool _Continue = false) :
            _Stream(_Target), _Flags(_Target.flags()), _Fill(_Target.fill()), _First(!_Continue)
        {
            _Stream.flags(_Ios::dec | _Ios::left);
            _Stream.fill(_Stream.widen(' '));
        }

        _Rt_random_writer(const _Rt_random_writer &) = delete;
        _Rt_random_writer &operator=(const _Rt_random_writer &) = delete;

        ~_Rt_random_writer()
        {
            _Stream.flags(_Flags);
            _Stream.fill(_Fill);
        }

        template <class _Ty>
        void
        _Put(
            _Ty _Value)
        {
            char _Buffer[64];
            char *_Cursor = _Buffer;

            if (!_First)
                *_Cursor++ = ' ';
            _First = false;

            to_chars_result _Result;
            if constexpr (is_same_v<_Ty, bool>)
                _Result = std::to_chars(_Cursor, _Buffer + sizeof(_Buffer) - 1, _Value ? 1 : 0);
            else
                _Result = std::to_chars(_Cursor, _Buffer + sizeof(_Buffer) - 1, _Value);
            *_Result.ptr = '\0';
            _Stream << static_cast<const char *>(_Buffer);
        }

    private:
        basic_ostream<_Elem, _Traits> &_Stream;
        typename _Ios::fmtflags _Flags;
        _Elem _Fill;
        bool _First;
    };

    /* Reads values written by _Rt_random_writer; a bad token sets failbit */
    template <class _Elem, class _Traits>
    class _Rt_random_reader
    {
        using _Ios = basic_ios<_Elem, _Traits>;

    public:
        explicit _Rt_random_reader(
            basic_istream<_Elem, _Traits> &_Source) :
            _Stream(_Source), _Flags(_Source.flags())
        {
            _Stream.flags(_Ios::dec | _Ios::skipws);
        }

        _Rt_random_reader(const _Rt_random_reader &) = delete;
        _Rt_random_reader &operator=(const _Rt_random_reader &) = delete;

        ~_Rt_random_reader()
        {
            _Stream.flags(_Flags);
        }

        template <class _Ty>
        bool
        _Get(
            _Ty &_Value)
        {
            basic_string<_Elem, _Traits, allocator<_Elem>> _Token;
            char _Buffer[64];

            if (_Stream.fail())
                return false;
            _Stream >> _Token;
            if (_Stream.fail())
                return false;

            if (_Token.size() >= sizeof(_Buffer))
                return _Fail();
            for (size_t _Index = 0; _Index < _Token.size(); ++_Index)
            {
                _Buffer[_Index] = _Stream.narrow(_Token[_Index], '\0');
                if (_Buffer[_Index] == '\0')
                    return _Fail();
            }

            const char *const _End = _Buffer + _Token.size();
            from_chars_result _Result;
            if constexpr (is_same_v<_Ty, bool>)
            {
                int _Flag = 0;

                _Result = std::from_chars(_Buffer, _End, _Flag);
                if (_Flag != 0 && _Flag != 1)
                    return _Fail();
                _Value = _Flag != 0;
            }
            else
            {
                _Result = std::from_chars(_Buffer, _End, _Value);
            }

            if (_Result.ec != errc{} || _Result.ptr != _End)
                return _Fail();
            return true;
        }

    private:
        bool
        _Fail()
        {
            _Stream.setstate(_Ios::failbit);
            return false;
        }

        basic_istream<_Elem, _Traits> &_Stream;
        typename _Ios::fmtflags _Flags;
    };

    /* seed_seq */

    class seed_seq
    {
    public:
        using result_type = uint_least32_t;

        seed_seq() noexcept
        {
        }

        template <class _Ty>
        seed_seq(
            initializer_list<_Ty> _List) :
            seed_seq(_List.begin(), _List.end())
        {
        }

        template <class _InputIter>
        seed_seq(
            _InputIter _First,
            _InputIter _Last)
        {
            for (; _First != _Last; ++_First)
                _Values.push_back(static_cast<result_type>(*_First) & 0xFFFFFFFFu);
        }

        seed_seq(const seed_seq &) = delete;
        seed_seq &operator=(const seed_seq &) = delete;

        template <class _RandomIter>
        void
        generate(
            _RandomIter _Begin,
            _RandomIter _End)
        {
            using _Word = typename iterator_traits<_RandomIter>::value_type;

            if (_Begin == _End)
                return;

            const size_t _Count = static_cast<size_t>(_End - _Begin);
            const size_t _Size = _Values.size();
            size_t _Tail;

            if (_Count >= 623)
                _Tail = 11;
            else if (_Count >= 68)
                _Tail = 7;
            else if (_Count >= 39)
                _Tail = 5;
            else if (_Count >= 7)
                _Tail = 3;
            else
                _Tail = (_Count - 1) / 2;

            const size_t _P = (_Count - _Tail) / 2;
            const size_t _Q = _P + _Tail;
            const size_t _Rounds = _Size + 1 > _Count ? _Size + 1 : _Count;

            for (_RandomIter _Cursor = _Begin; _Cursor != _End; ++_Cursor)
                *_Cursor = static_cast<_Word>(0x8B8B8B8Bu);

            auto _At = [&_Begin](size_t _Index) -> uint_least32_t
            {
                return static_cast<uint_least32_t>(_Begin[static_cast<ptrdiff_t>(_Index)]) & 0xFFFFFFFFu;
            };
            auto _Set = [&_Begin](size_t _Index, uint_least32_t _Value)
            {
                _Begin[static_cast<ptrdiff_t>(_Index)] = static_cast<_Word>(_Value & 0xFFFFFFFFu);
            };
            auto _Mix = [](uint_least32_t _Value) -> uint_least32_t
            {
                return (_Value ^ (_Value >> 27)) & 0xFFFFFFFFu;
            };

            for (size_t _Round = 0; _Round < _Rounds; ++_Round)
            {
                const size_t _K = _Round % _Count;
                const size_t _KP = (_Round + _P) % _Count;
                const size_t _KQ = (_Round + _Q) % _Count;
                const size_t _KPrev = (_Round + _Count - 1) % _Count;
                const uint_least32_t _R1 = (1664525u * _Mix(_At(_K) ^ _At(_KP) ^ _At(_KPrev))) & 0xFFFFFFFFu;
                uint_least32_t _R2;

                if (_Round == 0)
                    _R2 = _R1 + static_cast<uint_least32_t>(_Size);
                else if (_Round <= _Size)
                    _R2 = _R1 + static_cast<uint_least32_t>(_K) + _Values[_Round - 1];
                else
                    _R2 = _R1 + static_cast<uint_least32_t>(_K);
                _R2 &= 0xFFFFFFFFu;

                _Set(_KP, _At(_KP) + _R1);
                _Set(_KQ, _At(_KQ) + _R2);
                _Set(_K, _R2);
            }

            for (size_t _Round = _Rounds; _Round < _Rounds + _Count; ++_Round)
            {
                const size_t _K = _Round % _Count;
                const size_t _KP = (_Round + _P) % _Count;
                const size_t _KQ = (_Round + _Q) % _Count;
                const size_t _KPrev = (_Round + _Count - 1) % _Count;
                const uint_least32_t _R3 = (1566083941u * _Mix(_At(_K) + _At(_KP) + _At(_KPrev))) & 0xFFFFFFFFu;
                const uint_least32_t _R4 = (_R3 - static_cast<uint_least32_t>(_K)) & 0xFFFFFFFFu;

                _Set(_KP, _At(_KP) ^ _R3);
                _Set(_KQ, _At(_KQ) ^ _R4);
                _Set(_K, _R4);
            }
        }

        size_t size() const noexcept { return _Values.size(); }

        template <class _OutputIter>
        void
        param(
            _OutputIter _Dest) const
        {
            for (size_t _Index = 0; _Index < _Values.size(); ++_Index)
            {
                *_Dest = _Values[_Index];
                ++_Dest;
            }
        }

    private:
        vector<result_type> _Values;
    };

    /* A seed sequence argument; excludes anything that converts to the result type and the engine itself */
    template <class _Sseq, class _Engine>
    concept _Rt_seed_sequence_for = !is_convertible_v<_Sseq, typename _Engine::result_type> &&
                                    !is_same_v<remove_cv_t<_Sseq>, _Engine>;

    /* linear_congruential_engine */

    template <class _UInt, _UInt _Multiplier, _UInt _Increment, _UInt _Modulus>
    class linear_congruential_engine
    {
        static_assert(is_unsigned_v<_UInt>, "linear_congruential_engine needs an unsigned type");
        static_assert(_Modulus == 0 || (_Multiplier < _Modulus && _Increment < _Modulus),
                      "linear_congruential_engine parameters must be below the modulus");

        /* The working modulus as a 64 bit value, 0 standing for 2^64 */
        static constexpr unsigned long long _Mod =
            _Modulus != 0 ? static_cast<unsigned long long>(_Modulus)
                          : (numeric_limits<_UInt>::digits >= 64 ? 0ULL : 1ULL << (numeric_limits<_UInt>::digits & 63));

        static constexpr unsigned long long
        _Reduce(
            unsigned long long _Value) noexcept
        {
            if constexpr (_Mod == 0)
                return _Value;
            else
                return _Value % _Mod;
        }

    public:
        using result_type = _UInt;

        static constexpr result_type multiplier = _Multiplier;
        static constexpr result_type increment = _Increment;
        static constexpr result_type modulus = _Modulus;
        static constexpr result_type min() { return _Increment == 0u ? 1u : 0u; }
        static constexpr result_type max() { return static_cast<result_type>(_Modulus - 1u); }
        static constexpr result_type default_seed = 1u;

        linear_congruential_engine() : linear_congruential_engine(default_seed)
        {
        }

        explicit linear_congruential_engine(
            result_type _Seed)
        {
            seed(_Seed);
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, linear_congruential_engine>
        explicit linear_congruential_engine(
            _Sseq &_Sequence)
        {
            seed(_Sequence);
        }

        void
        seed(
            result_type _Seed = default_seed)
        {
            const unsigned long long _Value = _Reduce(static_cast<unsigned long long>(_Seed));

            if (_Reduce(static_cast<unsigned long long>(_Increment)) == 0 && _Value == 0)
                _State = 1;
            else
                _State = static_cast<result_type>(_Value);
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, linear_congruential_engine>
        void
        seed(
            _Sseq &_Sequence)
        {
            /* k = ceil(log2(m) / 32) words after the three skipped ones */
            constexpr size_t _Words = _Mod == 0 || _Mod > 0x100000000ULL ? 2 : 1;
            uint_least32_t _Array[_Words + 3];
            unsigned long long _Sum = 0;

            _Sequence.generate(_Array + 0, _Array + _Words + 3);
            for (size_t _Index = 0; _Index < _Words; ++_Index)
                _Sum |= static_cast<unsigned long long>(_Array[_Index + 3] & 0xFFFFFFFFu) << (32 * _Index);

            _Sum = _Reduce(_Sum);
            if (_Reduce(static_cast<unsigned long long>(_Increment)) == 0 && _Sum == 0)
                _State = 1;
            else
                _State = static_cast<result_type>(_Sum);
        }

        result_type
        operator()()
        {
            const unsigned long long _Value = static_cast<unsigned long long>(_State);
            const unsigned long long _Mul = static_cast<unsigned long long>(_Multiplier);
            const unsigned long long _Inc = static_cast<unsigned long long>(_Increment);
            unsigned long long _Next;

            if constexpr (_Mod == 0)
            {
                _Next = _Mul * _Value + _Inc;
            }
            else if constexpr (_Mod <= 0x100000000ULL)
            {
                _Next = (_Mul * _Value + _Inc) % _Mod;
            }
            else if constexpr ((_Mod & (_Mod - 1)) == 0)
            {
                _Next = (_Mul * _Value + _Inc) & (_Mod - 1);
            }
            else
            {
                unsigned long long _High;
                unsigned long long _Quotient;
                const unsigned long long _Low = std::_Rt_random_mul_wide(_Mul, _Value, _High);

                _Next = std::_Rt_random_div_wide(_High, _Low, _Mod, _Quotient);
                _Next = _Next >= _Mod - _Inc ? _Next - (_Mod - _Inc) : _Next + _Inc;
            }

            _State = static_cast<result_type>(_Next);
            return _State;
        }

        void
        discard(
            unsigned long long _Count)
        {
            for (; _Count != 0; --_Count)
                (*this)();
        }

        friend bool
        operator==(
            const linear_congruential_engine &_Left,
            const linear_congruential_engine &_Right)
        {
            return _Left._State == _Right._State;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const linear_congruential_engine &_Engine)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            _Writer._Put(_Engine._State);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            linear_congruential_engine &_Engine)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            result_type _Value;

            if (_Reader._Get(_Value))
                _Engine._State = _Value;
            return _Stream;
        }

    private:
        result_type _State;
    };

    /* mersenne_twister_engine */

    template <class _UInt, size_t _W, size_t _N, size_t _M, size_t _R, _UInt _A, size_t _U, _UInt _D, size_t _S, _UInt _B,
              size_t _T, _UInt _C, size_t _L, _UInt _F>
    class mersenne_twister_engine
    {
        static_assert(is_unsigned_v<_UInt>, "mersenne_twister_engine needs an unsigned type");
        static_assert(0 < _M && _M <= _N, "mersenne_twister_engine needs 0 < m <= n");
        static_assert(2u < _W && _W <= static_cast<size_t>(numeric_limits<_UInt>::digits), "mersenne_twister_engine word size out of range");
        static_assert(_R <= _W && _U <= _W && _S <= _W && _T <= _W && _L <= _W, "mersenne_twister_engine shift out of range");

        static constexpr _UInt _Mask = std::_Rt_random_low_mask<_UInt>(_W);
        static constexpr _UInt _LowerMask = std::_Rt_random_low_mask<_UInt>(_R);
        static constexpr _UInt _UpperMask = static_cast<_UInt>(_Mask & ~_LowerMask);

        static_assert(_A <= _Mask && _B <= _Mask && _C <= _Mask && _D <= _Mask && _F <= _Mask,
                      "mersenne_twister_engine constants must fit in w bits");

    public:
        using result_type = _UInt;

        static constexpr size_t word_size = _W;
        static constexpr size_t state_size = _N;
        static constexpr size_t shift_size = _M;
        static constexpr size_t mask_bits = _R;
        static constexpr _UInt xor_mask = _A;
        static constexpr size_t tempering_u = _U;
        static constexpr _UInt tempering_d = _D;
        static constexpr size_t tempering_s = _S;
        static constexpr _UInt tempering_b = _B;
        static constexpr size_t tempering_t = _T;
        static constexpr _UInt tempering_c = _C;
        static constexpr size_t tempering_l = _L;
        static constexpr _UInt initialization_multiplier = _F;
        static constexpr result_type min() { return 0; }
        static constexpr result_type max() { return _Mask; }
        static constexpr result_type default_seed = 5489u;

        mersenne_twister_engine() : mersenne_twister_engine(default_seed)
        {
        }

        explicit mersenne_twister_engine(
            result_type _Seed)
        {
            seed(_Seed);
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, mersenne_twister_engine>
        explicit mersenne_twister_engine(
            _Sseq &_Sequence)
        {
            seed(_Sequence);
        }

        void
        seed(
            result_type _Seed = default_seed)
        {
            _State[0] = static_cast<_UInt>(_Seed & _Mask);
            for (size_t _Pos = 1; _Pos < _N; ++_Pos)
            {
                const _UInt _Prev = _State[_Pos - 1];

                _State[_Pos] = static_cast<_UInt>((_F * (_Prev ^ (_Prev >> (_W - 2))) + static_cast<_UInt>(_Pos)) & _Mask);
            }
            _Index = 0;
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, mersenne_twister_engine>
        void
        seed(
            _Sseq &_Sequence)
        {
            constexpr size_t _Words = (_W + 31) / 32;
            uint_least32_t _Array[_N * _Words];
            bool _AllZero = true;

            _Sequence.generate(_Array + 0, _Array + _N * _Words);
            for (size_t _Pos = 0; _Pos < _N; ++_Pos)
            {
                unsigned long long _Value = 0;

                for (size_t _Word = 0; _Word < _Words; ++_Word)
                    _Value |= static_cast<unsigned long long>(_Array[_Pos * _Words + _Word] & 0xFFFFFFFFu) << (32 * _Word);
                _State[_Pos] = static_cast<_UInt>(_Value & _Mask);
            }

            /* An all zero state would stay zero forever */
            if ((_State[0] & _UpperMask) != 0)
                _AllZero = false;
            for (size_t _Pos = 1; _AllZero && _Pos < _N; ++_Pos)
            {
                if (_State[_Pos] != 0)
                    _AllZero = false;
            }
            if (_AllZero)
                _State[0] = static_cast<_UInt>(static_cast<_UInt>(1) << (_W - 1));
            _Index = 0;
        }

        result_type
        operator()()
        {
            const size_t _Next = _Index + 1 == _N ? 0 : _Index + 1;
            const size_t _Shifted = _Index + _M >= _N ? _Index + _M - _N : _Index + _M;
            const _UInt _Joined = static_cast<_UInt>((_State[_Index] & _UpperMask) | (_State[_Next] & _LowerMask));
            _UInt _Value = static_cast<_UInt>(_State[_Shifted] ^ (_Joined >> 1) ^ ((_Joined & 1u) ? _A : static_cast<_UInt>(0)));

            _State[_Index] = _Value;
            _Index = _Next;

            _Value = static_cast<_UInt>(_Value ^ ((_Value >> _U) & _D));
            _Value = static_cast<_UInt>(_Value ^ ((_Value << _S) & _B));
            _Value = static_cast<_UInt>(_Value ^ ((_Value << _T) & _C));
            _Value = static_cast<_UInt>(_Value ^ (_Value >> _L));
            return static_cast<result_type>(_Value & _Mask);
        }

        void
        discard(
            unsigned long long _Count)
        {
            for (; _Count != 0; --_Count)
                (*this)();
        }

        friend bool
        operator==(
            const mersenne_twister_engine &_Left,
            const mersenne_twister_engine &_Right)
        {
            for (size_t _Offset = 0; _Offset < _N; ++_Offset)
            {
                if (_Left._At(_Offset) != _Right._At(_Offset))
                    return false;
            }
            return true;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const mersenne_twister_engine &_Engine)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            for (size_t _Offset = 0; _Offset < _N; ++_Offset)
                _Writer._Put(_Engine._At(_Offset));
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            mersenne_twister_engine &_Engine)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _UInt _Read[_N];

            for (size_t _Offset = 0; _Offset < _N; ++_Offset)
            {
                if (!_Reader._Get(_Read[_Offset]))
                    return _Stream;
            }
            for (size_t _Offset = 0; _Offset < _N; ++_Offset)
                _Engine._State[_Offset] = static_cast<_UInt>(_Read[_Offset] & _Mask);
            _Engine._Index = 0;
            return _Stream;
        }

    private:
        /* Oldest value first, as the standard orders the state */
        _UInt
        _At(
            size_t _Offset) const noexcept
        {
            const size_t _Position = _Index + _Offset;
            return _State[_Position >= _N ? _Position - _N : _Position];
        }

        _UInt _State[_N];
        size_t _Index;
    };

    /* subtract_with_carry_engine */

    template <class _UInt, size_t _W, size_t _S, size_t _R>
    class subtract_with_carry_engine
    {
        static_assert(is_unsigned_v<_UInt>, "subtract_with_carry_engine needs an unsigned type");
        static_assert(0u < _S && _S < _R, "subtract_with_carry_engine needs 0 < s < r");
        static_assert(0u < _W && _W <= static_cast<size_t>(numeric_limits<_UInt>::digits), "subtract_with_carry_engine word size out of range");

        static constexpr _UInt _Mask = std::_Rt_random_low_mask<_UInt>(_W);

    public:
        using result_type = _UInt;

        static constexpr size_t word_size = _W;
        static constexpr size_t short_lag = _S;
        static constexpr size_t long_lag = _R;
        static constexpr result_type min() { return 0; }
        static constexpr result_type max() { return _Mask; }
        static constexpr uint_least32_t default_seed = 19780503u;

        subtract_with_carry_engine() : subtract_with_carry_engine(default_seed)
        {
        }

        explicit subtract_with_carry_engine(
            result_type _Seed)
        {
            seed(_Seed);
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, subtract_with_carry_engine>
        explicit subtract_with_carry_engine(
            _Sseq &_Sequence)
        {
            seed(_Sequence);
        }

        void
        seed(
            result_type _Seed = default_seed)
        {
            /* The 32 bit form of LWG 3809; reducing first gives the values the result type form would */
            constexpr size_t _Words = (_W + 31) / 32;
            linear_congruential_engine<uint_least32_t, 40014u, 0u, 2147483563u> _Source(
                _Seed == 0u ? default_seed : static_cast<uint_least32_t>(_Seed % 2147483563u));

            for (size_t _Pos = 0; _Pos < _R; ++_Pos)
            {
                unsigned long long _Value = 0;

                for (size_t _Word = 0; _Word < _Words; ++_Word)
                    _Value |= (static_cast<unsigned long long>(_Source()) & 0xFFFFFFFFULL) << (32 * _Word);
                _State[_Pos] = static_cast<_UInt>(_Value & _Mask);
            }
            _Carry = _State[_R - 1] == 0 ? 1 : 0;
            _Index = 0;
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, subtract_with_carry_engine>
        void
        seed(
            _Sseq &_Sequence)
        {
            constexpr size_t _Words = (_W + 31) / 32;
            uint_least32_t _Array[_R * _Words];

            _Sequence.generate(_Array + 0, _Array + _R * _Words);
            for (size_t _Pos = 0; _Pos < _R; ++_Pos)
            {
                unsigned long long _Value = 0;

                for (size_t _Word = 0; _Word < _Words; ++_Word)
                    _Value |= static_cast<unsigned long long>(_Array[_Pos * _Words + _Word] & 0xFFFFFFFFu) << (32 * _Word);
                _State[_Pos] = static_cast<_UInt>(_Value & _Mask);
            }
            _Carry = _State[_R - 1] == 0 ? 1 : 0;
            _Index = 0;
        }

        result_type
        operator()()
        {
            const size_t _Short = _Index + (_R - _S) >= _R ? _Index - _S : _Index + (_R - _S);
            const _UInt _Minuend = _State[_Short];
            const _UInt _Subtrahend = _State[_Index];
            _UInt _Value;

            /* X(i) = X(i-s) - X(i-r) - c, borrowing 2^w when that goes below zero */
            if (static_cast<unsigned long long>(_Minuend) >= static_cast<unsigned long long>(_Subtrahend) + _Carry)
            {
                _Value = static_cast<_UInt>(_Minuend - _Subtrahend - _Carry);
                _Carry = 0;
            }
            else
            {
                _Value = static_cast<_UInt>((_Minuend - _Subtrahend - _Carry) & _Mask);
                _Carry = 1;
            }

            _State[_Index] = _Value;
            _Index = _Index + 1 == _R ? 0 : _Index + 1;
            return _Value;
        }

        void
        discard(
            unsigned long long _Count)
        {
            for (; _Count != 0; --_Count)
                (*this)();
        }

        friend bool
        operator==(
            const subtract_with_carry_engine &_Left,
            const subtract_with_carry_engine &_Right)
        {
            if (_Left._Carry != _Right._Carry)
                return false;
            for (size_t _Offset = 0; _Offset < _R; ++_Offset)
            {
                if (_Left._At(_Offset) != _Right._At(_Offset))
                    return false;
            }
            return true;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const subtract_with_carry_engine &_Engine)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            for (size_t _Offset = 0; _Offset < _R; ++_Offset)
                _Writer._Put(_Engine._At(_Offset));
            _Writer._Put(_Engine._Carry);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            subtract_with_carry_engine &_Engine)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            _UInt _Read[_R];
            unsigned int _ReadCarry;

            for (size_t _Offset = 0; _Offset < _R; ++_Offset)
            {
                if (!_Reader._Get(_Read[_Offset]))
                    return _Stream;
            }
            if (!_Reader._Get(_ReadCarry))
                return _Stream;

            for (size_t _Offset = 0; _Offset < _R; ++_Offset)
                _Engine._State[_Offset] = static_cast<_UInt>(_Read[_Offset] & _Mask);
            _Engine._Carry = _ReadCarry != 0 ? 1u : 0u;
            _Engine._Index = 0;
            return _Stream;
        }

    private:
        _UInt
        _At(
            size_t _Offset) const noexcept
        {
            const size_t _Position = _Index + _Offset;
            return _State[_Position >= _R ? _Position - _R : _Position];
        }

        _UInt _State[_R];
        unsigned int _Carry;
        size_t _Index;
    };

    /* discard_block_engine */

    template <class _Engine, size_t _P, size_t _R>
    class discard_block_engine
    {
        static_assert(0 < _R && _R <= _P, "discard_block_engine needs 0 < r <= p");

    public:
        using result_type = typename _Engine::result_type;

        static constexpr size_t block_size = _P;
        static constexpr size_t used_block = _R;
        static constexpr result_type min() { return _Engine::min(); }
        static constexpr result_type max() { return _Engine::max(); }

        discard_block_engine() : _Base(), _Used(0)
        {
        }

        explicit discard_block_engine(
            const _Engine &_Source) :
            _Base(_Source), _Used(0)
        {
        }

        explicit discard_block_engine(
            _Engine &&_Source) :
            _Base(static_cast<_Engine &&>(_Source)), _Used(0)
        {
        }

        explicit discard_block_engine(
            result_type _Seed) :
            _Base(_Seed), _Used(0)
        {
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, discard_block_engine>
        explicit discard_block_engine(
            _Sseq &_Sequence) :
            _Base(_Sequence), _Used(0)
        {
        }

        void
        seed()
        {
            _Base.seed();
            _Used = 0;
        }

        void
        seed(
            result_type _Seed)
        {
            _Base.seed(_Seed);
            _Used = 0;
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, discard_block_engine>
        void
        seed(
            _Sseq &_Sequence)
        {
            _Base.seed(_Sequence);
            _Used = 0;
        }

        result_type
        operator()()
        {
            if (_Used >= _R)
            {
                _Base.discard(static_cast<unsigned long long>(_P - _R));
                _Used = 0;
            }
            ++_Used;
            return _Base();
        }

        void
        discard(
            unsigned long long _Count)
        {
            for (; _Count != 0; --_Count)
                (*this)();
        }

        const _Engine &base() const noexcept { return _Base; }

        friend bool
        operator==(
            const discard_block_engine &_Left,
            const discard_block_engine &_Right)
        {
            return _Left._Base == _Right._Base && _Left._Used == _Right._Used;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const discard_block_engine &_Self)
        {
            _Stream << _Self._Base;
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream, true);
            _Writer._Put(_Self._Used);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            discard_block_engine &_Self)
        {
            _Engine _Read;
            size_t _Count;

            _Stream >> _Read;
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            if (_Reader._Get(_Count) && _Count <= _R)
            {
                _Self._Base = _Read;
                _Self._Used = _Count;
            }
            return _Stream;
        }

    private:
        _Engine _Base;
        size_t _Used;
    };

    /* independent_bits_engine */

    /* Draw layout for independent_bits_engine: how many draws, of how many bits, and the rejection limits */
    struct _Rt_random_bits_plan
    {
        size_t _Draws;
        size_t _Small;
        size_t _SmallBits;
        unsigned long long _SmallLimit;
        unsigned long long _LargeLimit;
    };

    /* y = 2^b * floor(R / 2^b), where 0 stands for 2^64 and means no rejection */
    _RTCPP_NODISCARD constexpr unsigned long long
    _Rt_random_bits_limit(
        bool _Full,
        unsigned long long _Span,
        size_t _Width) noexcept
    {
        if (_Full || _Width >= 64)
            return 0;
        return (_Span >> _Width) << _Width;
    }

    /* _Range is max - min of the base engine, so the span R is _Range + 1 and may be 2^64 */
    _RTCPP_NODISCARD constexpr _Rt_random_bits_plan
    _Rt_random_plan_bits(
        unsigned long long _Range,
        size_t _Bits) noexcept
    {
        _Rt_random_bits_plan _Plan{};
        const bool _Full = _Range == ~0ULL;
        const unsigned long long _Span = _Range + 1;
        size_t _Log = 0;

        if (_Full)
        {
            _Log = 64;
        }
        else
        {
            while (_Log < 63 && (1ULL << (_Log + 1)) <= _Span)
                ++_Log;
        }

        size_t _Draws = (_Bits + _Log - 1) / _Log;
        for (int _Attempt = 0; _Attempt < 2; ++_Attempt)
        {
            const size_t _Width = _Bits / _Draws;
            const unsigned long long _Lower = std::_Rt_random_bits_limit(_Full, _Span, _Width);

            _Plan._Draws = _Draws;
            _Plan._SmallBits = _Width;
            _Plan._Small = _Draws - _Bits % _Draws;
            _Plan._SmallLimit = _Lower;
            _Plan._LargeLimit = std::_Rt_random_bits_limit(_Full, _Span, _Width + 1);

            if (_Full || _Span - _Lower <= _Lower / _Draws)
                break;
            ++_Draws;
        }
        return _Plan;
    }

    template <class _Engine, size_t _W, class _UInt>
    class independent_bits_engine
    {
        static_assert(is_unsigned_v<_UInt>, "independent_bits_engine needs an unsigned type");
        static_assert(0u < _W && _W <= static_cast<size_t>(numeric_limits<_UInt>::digits), "independent_bits_engine width out of range");

        static constexpr _Rt_random_bits_plan _Plan = std::_Rt_random_plan_bits(
            static_cast<unsigned long long>(_Engine::max()) - static_cast<unsigned long long>(_Engine::min()), _W);

    public:
        using result_type = _UInt;

        static constexpr result_type min() { return 0; }
        static constexpr result_type max() { return std::_Rt_random_low_mask<_UInt>(_W); }

        independent_bits_engine() : _Base()
        {
        }

        explicit independent_bits_engine(
            const _Engine &_Source) :
            _Base(_Source)
        {
        }

        explicit independent_bits_engine(
            _Engine &&_Source) :
            _Base(static_cast<_Engine &&>(_Source))
        {
        }

        explicit independent_bits_engine(
            result_type _Seed) :
            _Base(static_cast<typename _Engine::result_type>(_Seed))
        {
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, independent_bits_engine>
        explicit independent_bits_engine(
            _Sseq &_Sequence) :
            _Base(_Sequence)
        {
        }

        void seed() { _Base.seed(); }

        void
        seed(
            result_type _Seed)
        {
            _Base.seed(static_cast<typename _Engine::result_type>(_Seed));
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, independent_bits_engine>
        void
        seed(
            _Sseq &_Sequence)
        {
            _Base.seed(_Sequence);
        }

        result_type
        operator()()
        {
            unsigned long long _Result = 0;

            for (size_t _Draw = 0; _Draw < _Plan._Draws; ++_Draw)
            {
                const bool _Small = _Draw < _Plan._Small;
                const size_t _Width = _Small ? _Plan._SmallBits : _Plan._SmallBits + 1;
                const unsigned long long _Limit = _Small ? _Plan._SmallLimit : _Plan._LargeLimit;
                unsigned long long _Value;

                do
                {
                    _Value = static_cast<unsigned long long>(_Base()) - static_cast<unsigned long long>(_Engine::min());
                } while (_Limit != 0 && _Value >= _Limit);

                if (_Width >= 64)
                    _Result = _Value;
                else
                    _Result = (_Result << _Width) + (_Value & ((1ULL << _Width) - 1));
            }
            return static_cast<result_type>(_Result);
        }

        void
        discard(
            unsigned long long _Count)
        {
            for (; _Count != 0; --_Count)
                (*this)();
        }

        const _Engine &base() const noexcept { return _Base; }

        friend bool
        operator==(
            const independent_bits_engine &_Left,
            const independent_bits_engine &_Right)
        {
            return _Left._Base == _Right._Base;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const independent_bits_engine &_Self)
        {
            return _Stream << _Self._Base;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            independent_bits_engine &_Self)
        {
            return _Stream >> _Self._Base;
        }

    private:
        _Engine _Base;
    };

    /* shuffle_order_engine */

    template <class _Engine, size_t _K>
    class shuffle_order_engine
    {
        static_assert(0u < _K, "shuffle_order_engine needs a nonempty table");

    public:
        using result_type = typename _Engine::result_type;

        static constexpr size_t table_size = _K;
        static constexpr result_type min() { return _Engine::min(); }
        static constexpr result_type max() { return _Engine::max(); }

        shuffle_order_engine() : _Base()
        {
            _Fill();
        }

        explicit shuffle_order_engine(
            const _Engine &_Source) :
            _Base(_Source)
        {
            _Fill();
        }

        explicit shuffle_order_engine(
            _Engine &&_Source) :
            _Base(static_cast<_Engine &&>(_Source))
        {
            _Fill();
        }

        explicit shuffle_order_engine(
            result_type _Seed) :
            _Base(_Seed)
        {
            _Fill();
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, shuffle_order_engine>
        explicit shuffle_order_engine(
            _Sseq &_Sequence) :
            _Base(_Sequence)
        {
            _Fill();
        }

        void
        seed()
        {
            _Base.seed();
            _Fill();
        }

        void
        seed(
            result_type _Seed)
        {
            _Base.seed(_Seed);
            _Fill();
        }

        template <class _Sseq>
            requires _Rt_seed_sequence_for<_Sseq, shuffle_order_engine>
        void
        seed(
            _Sseq &_Sequence)
        {
            _Base.seed(_Sequence);
            _Fill();
        }

        /* j = floor(k * (Y - min) / (max - min + 1)) picks the slot to hand out */
        result_type
        operator()()
        {
            constexpr unsigned long long _Range = static_cast<unsigned long long>(_Engine::max()) - static_cast<unsigned long long>(_Engine::min());
            const unsigned long long _Offset = static_cast<unsigned long long>(_Last) - static_cast<unsigned long long>(_Engine::min());
            unsigned long long _High;
            const unsigned long long _Low = std::_Rt_random_mul_wide(static_cast<unsigned long long>(_K), _Offset, _High);
            unsigned long long _Slot;

            if constexpr (_Range == ~0ULL)
                _Slot = _High;
            else
                (void)std::_Rt_random_div_wide(_High, _Low, _Range + 1, _Slot);

            _Last = _Table[_Slot];
            _Table[_Slot] = _Base();
            return _Last;
        }

        void
        discard(
            unsigned long long _Count)
        {
            for (; _Count != 0; --_Count)
                (*this)();
        }

        const _Engine &base() const noexcept { return _Base; }

        friend bool
        operator==(
            const shuffle_order_engine &_Left,
            const shuffle_order_engine &_Right)
        {
            if (!(_Left._Base == _Right._Base) || _Left._Last != _Right._Last)
                return false;
            for (size_t _Slot = 0; _Slot < _K; ++_Slot)
            {
                if (_Left._Table[_Slot] != _Right._Table[_Slot])
                    return false;
            }
            return true;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const shuffle_order_engine &_Self)
        {
            _Stream << _Self._Base;
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream, true);
            for (size_t _Slot = 0; _Slot < _K; ++_Slot)
                _Writer._Put(_Self._Table[_Slot]);
            _Writer._Put(_Self._Last);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            shuffle_order_engine &_Self)
        {
            _Engine _Read;
            result_type _ReadTable[_K];
            result_type _ReadLast;

            _Stream >> _Read;
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            for (size_t _Slot = 0; _Slot < _K; ++_Slot)
            {
                if (!_Reader._Get(_ReadTable[_Slot]))
                    return _Stream;
            }
            if (!_Reader._Get(_ReadLast))
                return _Stream;

            _Self._Base = _Read;
            for (size_t _Slot = 0; _Slot < _K; ++_Slot)
                _Self._Table[_Slot] = _ReadTable[_Slot];
            _Self._Last = _ReadLast;
            return _Stream;
        }

    private:
        void
        _Fill()
        {
            for (size_t _Slot = 0; _Slot < _K; ++_Slot)
                _Table[_Slot] = _Base();
            _Last = _Base();
        }

        _Engine _Base;
        result_type _Table[_K];
        result_type _Last;
    };

    /* Engines with predefined parameters */

    using minstd_rand0 = linear_congruential_engine<uint_fast32_t, 16807, 0, 2147483647>;
    using minstd_rand = linear_congruential_engine<uint_fast32_t, 48271, 0, 2147483647>;
    using mt19937 = mersenne_twister_engine<uint_fast32_t, 32, 624, 397, 31, 0x9908B0DF, 11, 0xFFFFFFFF, 7, 0x9D2C5680, 15,
                                            0xEFC60000, 18, 1812433253>;
    using mt19937_64 = mersenne_twister_engine<uint_fast64_t, 64, 312, 156, 31, 0xB5026F5AA96619E9ULL, 29, 0x5555555555555555ULL, 17,
                                               0x71D67FFFEDA60000ULL, 37, 0xFFF7EEE000000000ULL, 43, 6364136223846793005ULL>;
    using ranlux24_base = subtract_with_carry_engine<uint_fast32_t, 24, 10, 24>;
    using ranlux48_base = subtract_with_carry_engine<uint_fast64_t, 48, 5, 12>;
    using ranlux24 = discard_block_engine<ranlux24_base, 223, 23>;
    using ranlux48 = discard_block_engine<ranlux48_base, 389, 11>;
    using knuth_b = shuffle_order_engine<minstd_rand0, 256>;
    using default_random_engine = mt19937;

    /* random_device, backed by the system generator in src/random.cpp */

    void _Rt_random_device_open();
    unsigned int _Rt_random_device_draw();

    class random_device
    {
    public:
        using result_type = unsigned int;

        static constexpr result_type min() { return numeric_limits<result_type>::min(); }
        static constexpr result_type max() { return numeric_limits<result_type>::max(); }

        random_device()
        {
            std::_Rt_random_device_open();
        }

        /* Every token selects the system generator */
        explicit random_device(
            const string &)
        {
            std::_Rt_random_device_open();
        }

        random_device(const random_device &) = delete;
        void operator=(const random_device &) = delete;

        result_type operator()() { return std::_Rt_random_device_draw(); }

        double entropy() const noexcept { return 32.0; }
    };

    /* generate_canonical */

    /* Smallest k with R^k >= 2^b, the number of draws for b bits */
    _RTCPP_NODISCARD constexpr size_t
    _Rt_random_canonical_draws(
        double _Span,
        size_t _Bits) noexcept
    {
        double _Target = 1.0;
        double _Reached = 1.0;
        size_t _Draws = 0;

        for (size_t _Index = 0; _Index < _Bits; ++_Index)
            _Target *= 2.0;
        while (_Reached < _Target)
        {
            _Reached *= _Span;
            ++_Draws;
        }
        return _Draws == 0 ? 1 : _Draws;
    }

    template <class _Real, size_t _Bits, class _Gen>
    _RTCPP_NODISCARD _Real
    generate_canonical(
        _Gen &_Generator)
    {
        static_assert(is_floating_point_v<_Real>, "generate_canonical needs a floating point type");

        constexpr size_t _Digits = static_cast<size_t>(numeric_limits<_Real>::digits);
        constexpr size_t _Wanted = _Bits < _Digits ? _Bits : _Digits;
        constexpr unsigned long long _Range = static_cast<unsigned long long>(_Gen::max()) - static_cast<unsigned long long>(_Gen::min());
        constexpr double _Span = static_cast<double>(_Range) + 1.0;
        constexpr size_t _Draws = std::_Rt_random_canonical_draws(_Span, _Wanted);
        _Real _Sum = 0;
        _Real _Scale = 1;

        for (size_t _Draw = 0; _Draw < _Draws; ++_Draw)
        {
            _Sum += static_cast<_Real>(static_cast<unsigned long long>(_Generator()) - static_cast<unsigned long long>(_Gen::min())) * _Scale;
            _Scale *= static_cast<_Real>(_Span);
        }

        /* Rounding can reach 1; the result stays in [0, 1) */
        const _Real _Result = _Sum / _Scale;
        if (_Result >= static_cast<_Real>(1))
            return static_cast<_Real>(1) - numeric_limits<_Real>::epsilon() / static_cast<_Real>(numeric_limits<_Real>::radix);
        return _Result;
    }
}

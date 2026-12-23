/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Discrete, piecewise constant and piecewise linear random number distributions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/random_distribution.h>
#include <initializer_list>
#include <vector>

namespace std
{
    /* Selects the constructor that installs already normalized values read back from a stream */
    struct _Rt_random_raw_tag
    {
        explicit _Rt_random_raw_tag() = default;
    };

    /* Running sums of _Mass scaled to end at 1; entries from the last nonzero mass on are exactly 1 */
    inline vector<double>
    _Rt_random_cumulative(
        const vector<double> &_Mass)
    {
        vector<double> _Sums(_Mass.size());
        double _Total = 0.0;
        size_t _LastPositive = 0;

        for (size_t _Index = 0; _Index < _Mass.size(); ++_Index)
        {
            _Total += _Mass[_Index];
            _Sums[_Index] = _Total;
            if (_Mass[_Index] > 0.0)
                _LastPositive = _Index;
        }
        for (size_t _Index = 0; _Index < _Sums.size(); ++_Index)
            _Sums[_Index] = _Index >= _LastPositive || !(_Total > 0.0) ? 1.0 : _Sums[_Index] / _Total;
        return _Sums;
    }

    /* First index whose running sum exceeds a uniform draw */
    template <class _Gen>
    _RTCPP_NODISCARD size_t
    _Rt_random_pick(
        _Gen &_Generator,
        const vector<double> &_Sums)
    {
        const double _Uniform = std::_Rt_random_unit(_Generator);
        size_t _Low = 0;
        size_t _High = _Sums.size() - 1;

        while (_Low < _High)
        {
            const size_t _Middle = _Low + (_High - _Low) / 2;

            if (_Sums[_Middle] > _Uniform)
                _High = _Middle;
            else
                _Low = _Middle + 1;
        }
        return _Low;
    }

    /* discrete_distribution */

    template <class _Int = int>
    class discrete_distribution
    {
        static_assert(_Rt_random_int_type<_Int>, "discrete_distribution needs a standard integer type");

    public:
        using result_type = _Int;

        class param_type
        {
        public:
            using distribution_type = discrete_distribution;

            param_type() : _Probabilities(1, 1.0)
            {
                _Sums = std::_Rt_random_cumulative(_Probabilities);
            }

            template <class _InputIter>
            param_type(
                _InputIter _First,
                _InputIter _Last)
            {
                for (; _First != _Last; ++_First)
                    _Probabilities.push_back(static_cast<double>(*_First));
                _Normalize();
            }

            param_type(
                initializer_list<double> _Weights) :
                _Probabilities(_Weights.begin(), _Weights.end())
            {
                _Normalize();
            }

            template <class _UnaryOp>
            param_type(
                size_t _Count,
                double _Low,
                double _High,
                _UnaryOp _Weight)
            {
                const size_t _Parts = _Count == 0 ? 1 : _Count;
                const double _Step = (_High - _Low) / static_cast<double>(_Parts);

                for (size_t _Index = 0; _Index < _Parts; ++_Index)
                    _Probabilities.push_back(static_cast<double>(_Weight(_Low + static_cast<double>(_Index) * _Step + _Step / 2)));
                _Normalize();
            }

            vector<double> probabilities() const { return _Probabilities; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._Probabilities == _Right._Probabilities;
            }

        private:
            friend class discrete_distribution;

            param_type(
                _Rt_random_raw_tag,
                vector<double> &&_Values) :
                _Probabilities(static_cast<vector<double> &&>(_Values))
            {
                _Sums = std::_Rt_random_cumulative(_Probabilities);
            }

            void
            _Normalize()
            {
                double _Total = 0.0;

                if (_Probabilities.empty())
                    _Probabilities.push_back(1.0);
                for (size_t _Index = 0; _Index < _Probabilities.size(); ++_Index)
                    _Total += _Probabilities[_Index];
                _RTCPP_ASSERT(_Total > 0.0, "discrete_distribution weights must have a positive sum");
                for (size_t _Index = 0; _Index < _Probabilities.size(); ++_Index)
                    _Probabilities[_Index] /= _Total;
                _Sums = std::_Rt_random_cumulative(_Probabilities);
            }

            vector<double> _Probabilities;
            vector<double> _Sums;
        };

        discrete_distribution() : _Parm()
        {
        }

        template <class _InputIter>
        discrete_distribution(
            _InputIter _First,
            _InputIter _Last) :
            _Parm(_First, _Last)
        {
        }

        discrete_distribution(
            initializer_list<double> _Weights) :
            _Parm(_Weights)
        {
        }

        template <class _UnaryOp>
        discrete_distribution(
            size_t _Count,
            double _Low,
            double _High,
            _UnaryOp _Weight) :
            _Parm(_Count, _Low, _High, _Weight)
        {
        }

        explicit discrete_distribution(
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
            return static_cast<result_type>(std::_Rt_random_pick(_Generator, _Values._Sums));
        }

        vector<double> probabilities() const { return _Parm.probabilities(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return 0; }
        result_type max() const { return static_cast<result_type>(_Parm._Probabilities.size() - 1); }

        friend bool
        operator==(
            const discrete_distribution &_Left,
            const discrete_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const discrete_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            const vector<double> _Values = _Self._Parm.probabilities();

            _Writer._Put(_Values.size());
            for (size_t _Index = 0; _Index < _Values.size(); ++_Index)
                _Writer._Put(_Values[_Index]);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            discrete_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            vector<double> _Values;
            size_t _Count;

            if (!_Reader._Get(_Count) || _Count == 0)
                return _Stream;
            for (size_t _Index = 0; _Index < _Count; ++_Index)
            {
                double _Value;

                if (!_Reader._Get(_Value))
                    return _Stream;
                _Values.push_back(_Value);
            }
            _Self._Parm = _Raw(static_cast<vector<double> &&>(_Values));
            return _Stream;
        }

    private:
        static param_type
        _Raw(
            vector<double> &&_Values)
        {
            return param_type(_Rt_random_raw_tag(), static_cast<vector<double> &&>(_Values));
        }

        param_type _Parm;
    };

    /* piecewise_constant_distribution */

    template <class _Real = double>
    class piecewise_constant_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "piecewise_constant_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = piecewise_constant_distribution;

            param_type()
            {
                _Default();
            }

            template <class _InputIterB, class _InputIterW>
            param_type(
                _InputIterB _FirstB,
                _InputIterB _LastB,
                _InputIterW _FirstW)
            {
                vector<double> _Weights;

                for (; _FirstB != _LastB; ++_FirstB)
                    _Bounds.push_back(static_cast<_Real>(*_FirstB));
                if (_Bounds.size() < 2)
                {
                    _Default();
                    return;
                }
                for (size_t _Index = 0; _Index + 1 < _Bounds.size(); ++_Index, ++_FirstW)
                    _Weights.push_back(static_cast<double>(*_FirstW));
                _FromWeights(_Weights);
            }

            template <class _UnaryOp>
            param_type(
                initializer_list<_Real> _List,
                _UnaryOp _Weight)
            {
                vector<double> _Weights;

                if (_List.size() < 2)
                {
                    _Default();
                    return;
                }
                _Bounds.assign(_List.begin(), _List.end());
                for (size_t _Index = 0; _Index + 1 < _Bounds.size(); ++_Index)
                    _Weights.push_back(static_cast<double>(_Weight((_Bounds[_Index] + _Bounds[_Index + 1]) / 2)));
                _FromWeights(_Weights);
            }

            template <class _UnaryOp>
            param_type(
                size_t _Count,
                _Real _Low,
                _Real _High,
                _UnaryOp _Weight)
            {
                const size_t _Parts = _Count == 0 ? 1 : _Count;
                const _Real _Step = (_High - _Low) / static_cast<_Real>(_Parts);
                vector<double> _Weights;

                for (size_t _Index = 0; _Index <= _Parts; ++_Index)
                    _Bounds.push_back(_Index == _Parts ? _High : _Low + static_cast<_Real>(_Index) * _Step);
                for (size_t _Index = 0; _Index < _Parts; ++_Index)
                    _Weights.push_back(static_cast<double>(_Weight(_Low + static_cast<_Real>(_Index) * _Step + _Step / 2)));
                _FromWeights(_Weights);
            }

            vector<_Real> intervals() const { return _Bounds; }
            vector<_Real> densities() const { return _Densities; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._Bounds == _Right._Bounds && _Left._Densities == _Right._Densities;
            }

        private:
            friend class piecewise_constant_distribution;

            param_type(
                _Rt_random_raw_tag,
                vector<_Real> &&_NewBounds,
                vector<_Real> &&_NewDensities) :
                _Bounds(static_cast<vector<_Real> &&>(_NewBounds)), _Densities(static_cast<vector<_Real> &&>(_NewDensities))
            {
                _Build();
            }

            void
            _Default()
            {
                _Bounds.assign({ _Real(0), _Real(1) });
                _Densities.assign({ _Real(1) });
                _Build();
            }

            void
            _FromWeights(
                const vector<double> &_Weights)
            {
                double _Total = 0.0;

                for (size_t _Index = 0; _Index < _Weights.size(); ++_Index)
                    _Total += _Weights[_Index];
                _RTCPP_ASSERT(_Total > 0.0, "piecewise_constant_distribution weights must have a positive sum");

                _Densities.clear();
                for (size_t _Index = 0; _Index < _Weights.size(); ++_Index)
                {
                    const double _Width = static_cast<double>(_Bounds[_Index + 1]) - static_cast<double>(_Bounds[_Index]);
                    _Densities.push_back(static_cast<_Real>(_Weights[_Index] / (_Total * _Width)));
                }
                _Build();
            }

            void
            _Build()
            {
                vector<double> _Mass;

                for (size_t _Index = 0; _Index < _Densities.size(); ++_Index)
                {
                    const double _Width = static_cast<double>(_Bounds[_Index + 1]) - static_cast<double>(_Bounds[_Index]);
                    _Mass.push_back(static_cast<double>(_Densities[_Index]) * _Width);
                }
                _Sums = std::_Rt_random_cumulative(_Mass);
            }

            vector<_Real> _Bounds;
            vector<_Real> _Densities;
            vector<double> _Sums;
        };

        piecewise_constant_distribution() : _Parm()
        {
        }

        template <class _InputIterB, class _InputIterW>
        piecewise_constant_distribution(
            _InputIterB _FirstB,
            _InputIterB _LastB,
            _InputIterW _FirstW) :
            _Parm(_FirstB, _LastB, _FirstW)
        {
        }

        template <class _UnaryOp>
        piecewise_constant_distribution(
            initializer_list<_Real> _List,
            _UnaryOp _Weight) :
            _Parm(_List, _Weight)
        {
        }

        template <class _UnaryOp>
        piecewise_constant_distribution(
            size_t _Count,
            _Real _Low,
            _Real _High,
            _UnaryOp _Weight) :
            _Parm(_Count, _Low, _High, _Weight)
        {
        }

        explicit piecewise_constant_distribution(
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
            const size_t _Slot = std::_Rt_random_pick(_Generator, _Values._Sums);
            return std::_Rt_random_uniform_real<_Real>(_Generator, _Values._Bounds[_Slot], _Values._Bounds[_Slot + 1]);
        }

        vector<_Real> intervals() const { return _Parm.intervals(); }
        vector<_Real> densities() const { return _Parm.densities(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return _Parm._Bounds.front(); }
        result_type max() const { return _Parm._Bounds.back(); }

        friend bool
        operator==(
            const piecewise_constant_distribution &_Left,
            const piecewise_constant_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const piecewise_constant_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            const vector<_Real> _Bounds = _Self._Parm.intervals();
            const vector<_Real> _Densities = _Self._Parm.densities();

            _Writer._Put(_Bounds.size() - 1);
            for (size_t _Index = 0; _Index < _Bounds.size(); ++_Index)
                _Writer._Put(_Bounds[_Index]);
            for (size_t _Index = 0; _Index < _Densities.size(); ++_Index)
                _Writer._Put(_Densities[_Index]);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            piecewise_constant_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            vector<_Real> _Bounds;
            vector<_Real> _Densities;
            size_t _Count;
            _Real _Value;

            if (!_Reader._Get(_Count) || _Count == 0)
                return _Stream;
            for (size_t _Index = 0; _Index <= _Count; ++_Index)
            {
                if (!_Reader._Get(_Value))
                    return _Stream;
                _Bounds.push_back(_Value);
            }
            for (size_t _Index = 0; _Index < _Count; ++_Index)
            {
                if (!_Reader._Get(_Value))
                    return _Stream;
                _Densities.push_back(_Value);
            }
            _Self._Parm = _Raw(static_cast<vector<_Real> &&>(_Bounds), static_cast<vector<_Real> &&>(_Densities));
            return _Stream;
        }

    private:
        static param_type
        _Raw(
            vector<_Real> &&_Bounds,
            vector<_Real> &&_Densities)
        {
            return param_type(_Rt_random_raw_tag(), static_cast<vector<_Real> &&>(_Bounds), static_cast<vector<_Real> &&>(_Densities));
        }

        param_type _Parm;
    };

    /* piecewise_linear_distribution */

    template <class _Real = double>
    class piecewise_linear_distribution
    {
        static_assert(_Rt_random_real_type<_Real>, "piecewise_linear_distribution needs a floating point type");

    public:
        using result_type = _Real;

        class param_type
        {
        public:
            using distribution_type = piecewise_linear_distribution;

            param_type()
            {
                _Default();
            }

            template <class _InputIterB, class _InputIterW>
            param_type(
                _InputIterB _FirstB,
                _InputIterB _LastB,
                _InputIterW _FirstW)
            {
                vector<double> _Weights;

                for (; _FirstB != _LastB; ++_FirstB)
                    _Bounds.push_back(static_cast<_Real>(*_FirstB));
                if (_Bounds.size() < 2)
                {
                    _Default();
                    return;
                }
                for (size_t _Index = 0; _Index < _Bounds.size(); ++_Index, ++_FirstW)
                    _Weights.push_back(static_cast<double>(*_FirstW));
                _FromWeights(_Weights);
            }

            template <class _UnaryOp>
            param_type(
                initializer_list<_Real> _List,
                _UnaryOp _Weight)
            {
                vector<double> _Weights;

                if (_List.size() < 2)
                {
                    _Default();
                    return;
                }
                _Bounds.assign(_List.begin(), _List.end());
                for (size_t _Index = 0; _Index < _Bounds.size(); ++_Index)
                    _Weights.push_back(static_cast<double>(_Weight(_Bounds[_Index])));
                _FromWeights(_Weights);
            }

            template <class _UnaryOp>
            param_type(
                size_t _Count,
                _Real _Low,
                _Real _High,
                _UnaryOp _Weight)
            {
                const size_t _Parts = _Count == 0 ? 1 : _Count;
                const _Real _Step = (_High - _Low) / static_cast<_Real>(_Parts);
                vector<double> _Weights;

                for (size_t _Index = 0; _Index <= _Parts; ++_Index)
                {
                    _Bounds.push_back(_Index == _Parts ? _High : _Low + static_cast<_Real>(_Index) * _Step);
                    _Weights.push_back(static_cast<double>(_Weight(_Bounds.back())));
                }
                _FromWeights(_Weights);
            }

            vector<_Real> intervals() const { return _Bounds; }
            vector<_Real> densities() const { return _Densities; }

            friend bool
            operator==(
                const param_type &_Left,
                const param_type &_Right)
            {
                return _Left._Bounds == _Right._Bounds && _Left._Densities == _Right._Densities;
            }

        private:
            friend class piecewise_linear_distribution;

            param_type(
                _Rt_random_raw_tag,
                vector<_Real> &&_NewBounds,
                vector<_Real> &&_NewDensities) :
                _Bounds(static_cast<vector<_Real> &&>(_NewBounds)), _Densities(static_cast<vector<_Real> &&>(_NewDensities))
            {
                _Build();
            }

            void
            _Default()
            {
                _Bounds.assign({ _Real(0), _Real(1) });
                _Densities.assign({ _Real(1), _Real(1) });
                _Build();
            }

            /* Densities are the weights scaled so the area under the polyline is 1 */
            void
            _FromWeights(
                const vector<double> &_Weights)
            {
                double _Area = 0.0;

                for (size_t _Index = 0; _Index + 1 < _Weights.size(); ++_Index)
                {
                    const double _Width = static_cast<double>(_Bounds[_Index + 1]) - static_cast<double>(_Bounds[_Index]);
                    _Area += (_Weights[_Index] + _Weights[_Index + 1]) * _Width / 2;
                }
                _RTCPP_ASSERT(_Area > 0.0, "piecewise_linear_distribution weights must enclose a positive area");

                _Densities.clear();
                for (size_t _Index = 0; _Index < _Weights.size(); ++_Index)
                    _Densities.push_back(static_cast<_Real>(_Weights[_Index] / _Area));
                _Build();
            }

            void
            _Build()
            {
                vector<double> _Mass;

                for (size_t _Index = 0; _Index + 1 < _Bounds.size(); ++_Index)
                {
                    const double _Width = static_cast<double>(_Bounds[_Index + 1]) - static_cast<double>(_Bounds[_Index]);
                    _Mass.push_back((static_cast<double>(_Densities[_Index]) + static_cast<double>(_Densities[_Index + 1])) * _Width / 2);
                }
                _Sums = std::_Rt_random_cumulative(_Mass);
            }

            vector<_Real> _Bounds;
            vector<_Real> _Densities;
            vector<double> _Sums;
        };

        piecewise_linear_distribution() : _Parm()
        {
        }

        template <class _InputIterB, class _InputIterW>
        piecewise_linear_distribution(
            _InputIterB _FirstB,
            _InputIterB _LastB,
            _InputIterW _FirstW) :
            _Parm(_FirstB, _LastB, _FirstW)
        {
        }

        template <class _UnaryOp>
        piecewise_linear_distribution(
            initializer_list<_Real> _List,
            _UnaryOp _Weight) :
            _Parm(_List, _Weight)
        {
        }

        template <class _UnaryOp>
        piecewise_linear_distribution(
            size_t _Count,
            _Real _Low,
            _Real _High,
            _UnaryOp _Weight) :
            _Parm(_Count, _Low, _High, _Weight)
        {
        }

        explicit piecewise_linear_distribution(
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

        /* Inverts the CDF of the linear density on the chosen interval, in a form without cancellation */
        template <class _Gen>
        result_type
        operator()(
            _Gen &_Generator,
            const param_type &_Values)
        {
            const size_t _Slot = std::_Rt_random_pick(_Generator, _Values._Sums);
            const double _Left = static_cast<double>(_Values._Bounds[_Slot]);
            const double _Right = static_cast<double>(_Values._Bounds[_Slot + 1]);
            const double _Start = static_cast<double>(_Values._Densities[_Slot]);
            const double _End = static_cast<double>(_Values._Densities[_Slot + 1]);

            for (;;)
            {
                const double _Uniform = std::_Rt_random_unit(_Generator);
                const double _Scaled = _Uniform * (_Start + _End);
                const double _Root = _Start + ::sqrt(_Start * _Start + (_End - _Start) * _Scaled);
                const double _Fraction = _Root > 0.0 ? _Scaled / _Root : 0.0;
                const _Real _Value = static_cast<_Real>(_Left + (_Right - _Left) * _Fraction);

                if (_Value < _Values._Bounds[_Slot + 1])
                    return _Value;
            }
        }

        vector<_Real> intervals() const { return _Parm.intervals(); }
        vector<_Real> densities() const { return _Parm.densities(); }
        param_type param() const { return _Parm; }

        void
        param(
            const param_type &_Value)
        {
            _Parm = _Value;
        }

        result_type min() const { return _Parm._Bounds.front(); }
        result_type max() const { return _Parm._Bounds.back(); }

        friend bool
        operator==(
            const piecewise_linear_distribution &_Left,
            const piecewise_linear_distribution &_Right)
        {
            return _Left._Parm == _Right._Parm;
        }

        template <class _Elem, class _Traits>
        friend basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const piecewise_linear_distribution &_Self)
        {
            _Rt_random_writer<_Elem, _Traits> _Writer(_Stream);

            const vector<_Real> _Bounds = _Self._Parm.intervals();
            const vector<_Real> _Densities = _Self._Parm.densities();

            _Writer._Put(_Bounds.size() - 1);
            for (size_t _Index = 0; _Index < _Bounds.size(); ++_Index)
                _Writer._Put(_Bounds[_Index]);
            for (size_t _Index = 0; _Index < _Densities.size(); ++_Index)
                _Writer._Put(_Densities[_Index]);
            return _Stream;
        }

        template <class _Elem, class _Traits>
        friend basic_istream<_Elem, _Traits> &
        operator>>(
            basic_istream<_Elem, _Traits> &_Stream,
            piecewise_linear_distribution &_Self)
        {
            _Rt_random_reader<_Elem, _Traits> _Reader(_Stream);
            vector<_Real> _Bounds;
            vector<_Real> _Densities;
            size_t _Count;
            _Real _Value;

            if (!_Reader._Get(_Count) || _Count == 0)
                return _Stream;
            for (size_t _Index = 0; _Index <= _Count; ++_Index)
            {
                if (!_Reader._Get(_Value))
                    return _Stream;
                _Bounds.push_back(_Value);
            }
            for (size_t _Index = 0; _Index <= _Count; ++_Index)
            {
                if (!_Reader._Get(_Value))
                    return _Stream;
                _Densities.push_back(_Value);
            }
            _Self._Parm = _Raw(static_cast<vector<_Real> &&>(_Bounds), static_cast<vector<_Real> &&>(_Densities));
            return _Stream;
        }

    private:
        static param_type
        _Raw(
            vector<_Real> &&_Bounds,
            vector<_Real> &&_Densities)
        {
            return param_type(_Rt_random_raw_tag(), static_cast<vector<_Real> &&>(_Bounds), static_cast<vector<_Real> &&>(_Densities));
        }

        param_type _Parm;
    };
}

/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     unique_ptr and default_delete
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/comparisons.h>
#include <rtcpp/hash.h>
#include <rtcpp/pointer_traits.h>
#include <type_traits>
#include <compare>
#include <iosfwd>

namespace std
{
    template <class _Ty>
    struct default_delete
    {
        constexpr default_delete() noexcept = default;

        template <class _Other>
            requires is_convertible_v<_Other *, _Ty *>
        default_delete(
            const default_delete<_Other> &) noexcept
        {
        }

        void
        operator()(
            _Ty *_Pointer) const
        {
            static_assert(sizeof(_Ty) > 0, "deleting an incomplete type");
            delete _Pointer;
        }
    };

    template <class _Ty>
    struct default_delete<_Ty[]>
    {
        constexpr default_delete() noexcept = default;

        template <class _Other>
            requires is_convertible_v<_Other (*)[], _Ty (*)[]>
        default_delete(
            const default_delete<_Other[]> &) noexcept
        {
        }

        template <class _Other>
            requires is_convertible_v<_Other (*)[], _Ty (*)[]>
        void
        operator()(
            _Other *_Pointer) const
        {
            static_assert(sizeof(_Other) > 0, "deleting an incomplete type");
            delete[] _Pointer;
        }
    };

    template <class _Ty, class _Deleter, class = void>
    struct _Rt_unique_pointer_type
    {
        using type = _Ty *;
    };

    template <class _Ty, class _Deleter>
    struct _Rt_unique_pointer_type<_Ty, _Deleter, void_t<typename remove_reference_t<_Deleter>::pointer>>
    {
        using type = typename remove_reference_t<_Deleter>::pointer;
    };

    /* Holds the pointer and the deleter, the deleter taking no space when it is empty */
    template <class _Pointer, class _Deleter>
    struct _Rt_unique_storage
    {
        _Pointer _Ptr;
        _RTCPP_NO_UNIQUE_ADDRESS _Deleter _Del;
    };

    template <class _Deleter>
    concept _Rt_unique_deleter_default_ok = is_default_constructible_v<_Deleter> && !is_pointer_v<_Deleter>;

    template <class _Ty, class _Deleter = default_delete<_Ty>>
    class unique_ptr
    {
    public:
        using pointer = typename _Rt_unique_pointer_type<_Ty, _Deleter>::type;
        using element_type = _Ty;
        using deleter_type = _Deleter;

        constexpr unique_ptr() noexcept
            requires _Rt_unique_deleter_default_ok<_Deleter>
            : _Data{ pointer(), _Deleter() }
        {
        }

        constexpr unique_ptr(
            nullptr_t) noexcept
            requires _Rt_unique_deleter_default_ok<_Deleter>
            : _Data{ pointer(), _Deleter() }
        {
        }

        explicit unique_ptr(
            type_identity_t<pointer> _Pointer) noexcept
            requires _Rt_unique_deleter_default_ok<_Deleter>
            : _Data{ _Pointer, _Deleter() }
        {
        }

        unique_ptr(
            type_identity_t<pointer> _Pointer,
            const _Deleter &_Del) noexcept
            requires(!is_reference_v<_Deleter> && is_copy_constructible_v<_Deleter>)
            : _Data{ _Pointer, _Del }
        {
        }

        unique_ptr(
            type_identity_t<pointer> _Pointer,
            _Deleter &&_Del) noexcept
            requires(!is_reference_v<_Deleter> && is_move_constructible_v<_Deleter>)
            : _Data{ _Pointer, static_cast<_Deleter &&>(_Del) }
        {
        }

        unique_ptr(
            type_identity_t<pointer> _Pointer,
            _Deleter &_Del) noexcept
            requires(is_lvalue_reference_v<_Deleter> && !is_const_v<remove_reference_t<_Deleter>>)
            : _Data{ _Pointer, _Del }
        {
        }

        unique_ptr(
            type_identity_t<pointer> _Pointer,
            const remove_reference_t<_Deleter> &_Del) noexcept
            requires(is_lvalue_reference_v<_Deleter> && is_const_v<remove_reference_t<_Deleter>>)
            : _Data{ _Pointer, _Del }
        {
        }

        unique_ptr(type_identity_t<pointer>, remove_reference_t<_Deleter> &&)
            requires is_lvalue_reference_v<_Deleter>
        = delete;

        unique_ptr(
            unique_ptr &&_Other) noexcept
            requires is_move_constructible_v<_Deleter>
            : _Data{ _Other.release(), static_cast<_Deleter &&>(_Other.get_deleter()) }
        {
        }

        template <class _Ty2, class _Deleter2>
            requires is_convertible_v<typename unique_ptr<_Ty2, _Deleter2>::pointer, pointer> && !is_array_v<_Ty2> &&
                     (is_reference_v<_Deleter> ? is_same_v<_Deleter2, _Deleter> : is_convertible_v<_Deleter2, _Deleter>)
        unique_ptr(
            unique_ptr<_Ty2, _Deleter2> &&_Other) noexcept
            : _Data{ _Other.release(), static_cast<_Deleter2 &&>(_Other.get_deleter()) }
        {
        }

        unique_ptr(const unique_ptr &) = delete;
        unique_ptr &operator=(const unique_ptr &) = delete;

        ~unique_ptr()
        {
            if (_Data._Ptr)
                _Data._Del(_Data._Ptr);
        }

        unique_ptr &
        operator=(
            unique_ptr &&_Other) noexcept
            requires is_move_assignable_v<_Deleter>
        {
            reset(_Other.release());
            _Data._Del = static_cast<_Deleter &&>(_Other._Data._Del);
            return *this;
        }

        template <class _Ty2, class _Deleter2>
            requires is_convertible_v<typename unique_ptr<_Ty2, _Deleter2>::pointer, pointer> && !is_array_v<_Ty2> &&
                     is_assignable_v<_Deleter &, _Deleter2 &&>
        unique_ptr &
        operator=(
            unique_ptr<_Ty2, _Deleter2> &&_Other) noexcept
        {
            reset(_Other.release());
            _Data._Del = static_cast<_Deleter2 &&>(_Other.get_deleter());
            return *this;
        }

        unique_ptr &
        operator=(
            nullptr_t) noexcept
        {
            reset();
            return *this;
        }

        _RTCPP_NODISCARD add_lvalue_reference_t<_Ty>
        operator*() const noexcept(noexcept(*declval<pointer>()))
        {
            return *_Data._Ptr;
        }

        _RTCPP_NODISCARD pointer operator->() const noexcept { return _Data._Ptr; }
        _RTCPP_NODISCARD pointer get() const noexcept { return _Data._Ptr; }
        _RTCPP_NODISCARD _Deleter &get_deleter() noexcept { return _Data._Del; }
        _RTCPP_NODISCARD const _Deleter &get_deleter() const noexcept { return _Data._Del; }
        explicit operator bool() const noexcept { return static_cast<bool>(_Data._Ptr); }

        pointer
        release() noexcept
        {
            pointer _Old = _Data._Ptr;
            _Data._Ptr = pointer();
            return _Old;
        }

        void
        reset(
            pointer _Pointer = pointer()) noexcept
        {
            pointer _Old = _Data._Ptr;
            _Data._Ptr = _Pointer;
            if (_Old)
                _Data._Del(_Old);
        }

        void
        swap(
            unique_ptr &_Other) noexcept
        {
            using std::swap;
            swap(_Data._Ptr, _Other._Data._Ptr);
            swap(_Data._Del, _Other._Data._Del);
        }

    private:
        template <class, class>
        friend class unique_ptr;

        _Rt_unique_storage<pointer, _Deleter> _Data;
    };

    template <class _Ty, class _Deleter>
    class unique_ptr<_Ty[], _Deleter>
    {
    public:
        using pointer = typename _Rt_unique_pointer_type<_Ty, _Deleter>::type;
        using element_type = _Ty;
        using deleter_type = _Deleter;

    private:
        /* A raw pointer is accepted only for the same type or a less cv-qualified array element */
        template <class _Other>
        static constexpr bool _Accepts_pointer =
            is_same_v<_Other, pointer> || is_same_v<_Other, nullptr_t> ||
            (is_same_v<pointer, element_type *> && is_pointer_v<_Other> &&
             is_convertible_v<remove_pointer_t<_Other> (*)[], element_type (*)[]>);

    public:
        constexpr unique_ptr() noexcept
            requires _Rt_unique_deleter_default_ok<_Deleter>
            : _Data{ pointer(), _Deleter() }
        {
        }

        constexpr unique_ptr(
            nullptr_t) noexcept
            requires _Rt_unique_deleter_default_ok<_Deleter>
            : _Data{ pointer(), _Deleter() }
        {
        }

        template <class _Other>
            requires _Rt_unique_deleter_default_ok<_Deleter> && _Accepts_pointer<_Other>
        explicit unique_ptr(
            _Other _Pointer) noexcept
            : _Data{ _Pointer, _Deleter() }
        {
        }

        template <class _Other>
            requires _Accepts_pointer<_Other> && (!is_reference_v<_Deleter> && is_copy_constructible_v<_Deleter>)
        unique_ptr(
            _Other _Pointer,
            const _Deleter &_Del) noexcept
            : _Data{ _Pointer, _Del }
        {
        }

        template <class _Other>
            requires _Accepts_pointer<_Other> && (!is_reference_v<_Deleter> && is_move_constructible_v<_Deleter>)
        unique_ptr(
            _Other _Pointer,
            _Deleter &&_Del) noexcept
            : _Data{ _Pointer, static_cast<_Deleter &&>(_Del) }
        {
        }

        template <class _Other>
            requires _Accepts_pointer<_Other> && is_lvalue_reference_v<_Deleter>
        unique_ptr(
            _Other _Pointer,
            _Deleter _Del) noexcept
            : _Data{ _Pointer, _Del }
        {
        }

        unique_ptr(
            unique_ptr &&_Other) noexcept
            requires is_move_constructible_v<_Deleter>
            : _Data{ _Other.release(), static_cast<_Deleter &&>(_Other.get_deleter()) }
        {
        }

        template <class _Ty2, class _Deleter2>
            requires is_array_v<_Ty2> && is_same_v<pointer, element_type *> &&
                     is_same_v<typename unique_ptr<_Ty2, _Deleter2>::pointer, typename unique_ptr<_Ty2, _Deleter2>::element_type *> &&
                     is_convertible_v<typename unique_ptr<_Ty2, _Deleter2>::element_type (*)[], element_type (*)[]> &&
                     (is_reference_v<_Deleter> ? is_same_v<_Deleter2, _Deleter> : is_convertible_v<_Deleter2, _Deleter>)
        unique_ptr(
            unique_ptr<_Ty2, _Deleter2> &&_Other) noexcept
            : _Data{ _Other.release(), static_cast<_Deleter2 &&>(_Other.get_deleter()) }
        {
        }

        unique_ptr(const unique_ptr &) = delete;
        unique_ptr &operator=(const unique_ptr &) = delete;

        ~unique_ptr()
        {
            if (_Data._Ptr)
                _Data._Del(_Data._Ptr);
        }

        unique_ptr &
        operator=(
            unique_ptr &&_Other) noexcept
            requires is_move_assignable_v<_Deleter>
        {
            reset(_Other.release());
            _Data._Del = static_cast<_Deleter &&>(_Other._Data._Del);
            return *this;
        }

        template <class _Ty2, class _Deleter2>
            requires is_array_v<_Ty2> && is_same_v<pointer, element_type *> &&
                     is_same_v<typename unique_ptr<_Ty2, _Deleter2>::pointer, typename unique_ptr<_Ty2, _Deleter2>::element_type *> &&
                     is_convertible_v<typename unique_ptr<_Ty2, _Deleter2>::element_type (*)[], element_type (*)[]> &&
                     is_assignable_v<_Deleter &, _Deleter2 &&>
        unique_ptr &
        operator=(
            unique_ptr<_Ty2, _Deleter2> &&_Other) noexcept
        {
            reset(_Other.release());
            _Data._Del = static_cast<_Deleter2 &&>(_Other.get_deleter());
            return *this;
        }

        unique_ptr &
        operator=(
            nullptr_t) noexcept
        {
            reset();
            return *this;
        }

        _RTCPP_NODISCARD _Ty &
        operator[](
            size_t _Index) const
        {
            return _Data._Ptr[_Index];
        }

        _RTCPP_NODISCARD pointer get() const noexcept { return _Data._Ptr; }
        _RTCPP_NODISCARD _Deleter &get_deleter() noexcept { return _Data._Del; }
        _RTCPP_NODISCARD const _Deleter &get_deleter() const noexcept { return _Data._Del; }
        explicit operator bool() const noexcept { return static_cast<bool>(_Data._Ptr); }

        pointer
        release() noexcept
        {
            pointer _Old = _Data._Ptr;
            _Data._Ptr = pointer();
            return _Old;
        }

        template <class _Other>
            requires _Accepts_pointer<_Other>
        void
        reset(
            _Other _Pointer) noexcept
        {
            pointer _Old = _Data._Ptr;
            _Data._Ptr = _Pointer;
            if (_Old)
                _Data._Del(_Old);
        }

        void
        reset(
            nullptr_t = nullptr) noexcept
        {
            reset(pointer());
        }

        void
        swap(
            unique_ptr &_Other) noexcept
        {
            using std::swap;
            swap(_Data._Ptr, _Other._Data._Ptr);
            swap(_Data._Del, _Other._Data._Del);
        }

    private:
        template <class, class>
        friend class unique_ptr;

        _Rt_unique_storage<pointer, _Deleter> _Data;
    };

    template <class _Ty, class... _Args>
        requires(!is_array_v<_Ty>)
    _RTCPP_NODISCARD unique_ptr<_Ty>
    make_unique(
        _Args &&..._Arguments)
    {
        return unique_ptr<_Ty>(new _Ty(static_cast<_Args &&>(_Arguments)...));
    }

    template <class _Ty>
        requires is_unbounded_array_v<_Ty>
    _RTCPP_NODISCARD unique_ptr<_Ty>
    make_unique(
        size_t _Count)
    {
        return unique_ptr<_Ty>(new remove_extent_t<_Ty>[_Count]());
    }

    template <class _Ty, class... _Args>
        requires is_bounded_array_v<_Ty>
    void make_unique(_Args &&...) = delete;

    template <class _Ty>
        requires(!is_array_v<_Ty>)
    _RTCPP_NODISCARD unique_ptr<_Ty>
    make_unique_for_overwrite()
    {
        return unique_ptr<_Ty>(new _Ty);
    }

    template <class _Ty>
        requires is_unbounded_array_v<_Ty>
    _RTCPP_NODISCARD unique_ptr<_Ty>
    make_unique_for_overwrite(
        size_t _Count)
    {
        return unique_ptr<_Ty>(new remove_extent_t<_Ty>[_Count]);
    }

    template <class _Ty, class... _Args>
        requires is_bounded_array_v<_Ty>
    void make_unique_for_overwrite(_Args &&...) = delete;

    template <class _Ty, class _Deleter>
        requires is_swappable_v<_Deleter>
    void
    swap(
        unique_ptr<_Ty, _Deleter> &_Left,
        unique_ptr<_Ty, _Deleter> &_Right) noexcept
    {
        _Left.swap(_Right);
    }

    template <class _Ty1, class _Deleter1, class _Ty2, class _Deleter2>
    _RTCPP_NODISCARD bool
    operator==(
        const unique_ptr<_Ty1, _Deleter1> &_Left,
        const unique_ptr<_Ty2, _Deleter2> &_Right)
    {
        return _Left.get() == _Right.get();
    }

    template <class _Ty1, class _Deleter1, class _Ty2, class _Deleter2>
    _RTCPP_NODISCARD bool
    operator<(
        const unique_ptr<_Ty1, _Deleter1> &_Left,
        const unique_ptr<_Ty2, _Deleter2> &_Right)
    {
        using _Common = common_type_t<typename unique_ptr<_Ty1, _Deleter1>::pointer, typename unique_ptr<_Ty2, _Deleter2>::pointer>;
        return less<_Common>()(_Left.get(), _Right.get());
    }

    template <class _Ty1, class _Deleter1, class _Ty2, class _Deleter2>
    _RTCPP_NODISCARD bool
    operator>(
        const unique_ptr<_Ty1, _Deleter1> &_Left,
        const unique_ptr<_Ty2, _Deleter2> &_Right)
    {
        return _Right < _Left;
    }

    template <class _Ty1, class _Deleter1, class _Ty2, class _Deleter2>
    _RTCPP_NODISCARD bool
    operator<=(
        const unique_ptr<_Ty1, _Deleter1> &_Left,
        const unique_ptr<_Ty2, _Deleter2> &_Right)
    {
        return !(_Right < _Left);
    }

    template <class _Ty1, class _Deleter1, class _Ty2, class _Deleter2>
    _RTCPP_NODISCARD bool
    operator>=(
        const unique_ptr<_Ty1, _Deleter1> &_Left,
        const unique_ptr<_Ty2, _Deleter2> &_Right)
    {
        return !(_Left < _Right);
    }

    template <class _Ty1, class _Deleter1, class _Ty2, class _Deleter2>
        requires three_way_comparable_with<typename unique_ptr<_Ty1, _Deleter1>::pointer, typename unique_ptr<_Ty2, _Deleter2>::pointer>
    _RTCPP_NODISCARD compare_three_way_result_t<typename unique_ptr<_Ty1, _Deleter1>::pointer, typename unique_ptr<_Ty2, _Deleter2>::pointer>
    operator<=>(
        const unique_ptr<_Ty1, _Deleter1> &_Left,
        const unique_ptr<_Ty2, _Deleter2> &_Right)
    {
        return compare_three_way()(_Left.get(), _Right.get());
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator==(
        const unique_ptr<_Ty, _Deleter> &_Left,
        nullptr_t) noexcept
    {
        return !_Left;
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator<(
        const unique_ptr<_Ty, _Deleter> &_Left,
        nullptr_t)
    {
        return less<typename unique_ptr<_Ty, _Deleter>::pointer>()(_Left.get(), nullptr);
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator<(
        nullptr_t,
        const unique_ptr<_Ty, _Deleter> &_Right)
    {
        return less<typename unique_ptr<_Ty, _Deleter>::pointer>()(nullptr, _Right.get());
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator>(
        const unique_ptr<_Ty, _Deleter> &_Left,
        nullptr_t)
    {
        return nullptr < _Left;
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator>(
        nullptr_t,
        const unique_ptr<_Ty, _Deleter> &_Right)
    {
        return _Right < nullptr;
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator<=(
        const unique_ptr<_Ty, _Deleter> &_Left,
        nullptr_t)
    {
        return !(nullptr < _Left);
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator<=(
        nullptr_t,
        const unique_ptr<_Ty, _Deleter> &_Right)
    {
        return !(_Right < nullptr);
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator>=(
        const unique_ptr<_Ty, _Deleter> &_Left,
        nullptr_t)
    {
        return !(_Left < nullptr);
    }

    template <class _Ty, class _Deleter>
    _RTCPP_NODISCARD bool
    operator>=(
        nullptr_t,
        const unique_ptr<_Ty, _Deleter> &_Right)
    {
        return !(nullptr < _Right);
    }

    template <class _Ty, class _Deleter>
        requires three_way_comparable<typename unique_ptr<_Ty, _Deleter>::pointer>
    _RTCPP_NODISCARD compare_three_way_result_t<typename unique_ptr<_Ty, _Deleter>::pointer>
    operator<=>(
        const unique_ptr<_Ty, _Deleter> &_Left,
        nullptr_t)
    {
        return compare_three_way()(_Left.get(), static_cast<typename unique_ptr<_Ty, _Deleter>::pointer>(nullptr));
    }

    template <class _Elem, class _Traits, class _Ty, class _Deleter>
        requires requires(basic_ostream<_Elem, _Traits> &_Stream, const unique_ptr<_Ty, _Deleter> &_Pointer) { _Stream << _Pointer.get(); }
    basic_ostream<_Elem, _Traits> &
    operator<<(
        basic_ostream<_Elem, _Traits> &_Stream,
        const unique_ptr<_Ty, _Deleter> &_Pointer)
    {
        _Stream << _Pointer.get();
        return _Stream;
    }

    template <class _Ty, class _Deleter>
        requires _Rt_is_hash_enabled<typename unique_ptr<_Ty, _Deleter>::pointer>
    struct hash<unique_ptr<_Ty, _Deleter>>
    {
        _RTCPP_NODISCARD size_t
        operator()(
            const unique_ptr<_Ty, _Deleter> &_Pointer) const noexcept(noexcept(hash<typename unique_ptr<_Ty, _Deleter>::pointer>()(_Pointer.get())))
        {
            return hash<typename unique_ptr<_Ty, _Deleter>::pointer>()(_Pointer.get());
        }
    };
}

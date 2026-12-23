/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     allocator and allocator_traits, shared by <memory>, <string> and the containers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/pointer_traits.h>
#include <rtcpp/allocator_arg.h>
#include <rtcpp/throw.h>
#include <type_traits>
#include <limits>
#include <new>

namespace std
{
    /* Allocations aligned beyond what operator new guarantees use the aligned forms */
    inline constexpr size_t _Rt_default_new_alignment = 16;

    template <size_t _Align>
    _RTCPP_NODISCARD constexpr void *
    _Rt_allocate_bytes(
        size_t _Bytes)
    {
        if constexpr (_Align > _Rt_default_new_alignment)
            return ::operator new(_Bytes, align_val_t{ _Align });
        else
            return ::operator new(_Bytes);
    }

    template <size_t _Align>
    constexpr void
    _Rt_deallocate_bytes(
        void *_Block,
        size_t _Bytes) noexcept
    {
        if constexpr (_Align > _Rt_default_new_alignment)
            ::operator delete(_Block, _Bytes, align_val_t{ _Align });
        else
            ::operator delete(_Block, _Bytes);
    }

    template <class _Ptr>
    struct allocation_result
    {
        _Ptr ptr;
        size_t count;
    };

    template <class _Ty>
    class allocator
    {
    public:
        static_assert(!is_const_v<_Ty> && !is_volatile_v<_Ty>, "allocator needs a cv-unqualified type");

        using value_type = _Ty;
        using size_type = size_t;
        using difference_type = ptrdiff_t;
        using propagate_on_container_move_assignment = true_type;
        using is_always_equal = true_type;

        constexpr allocator() noexcept = default;
        constexpr allocator(const allocator &) noexcept = default;

        template <class _Other>
        constexpr allocator(
            const allocator<_Other> &) noexcept
        {
        }

        constexpr ~allocator() = default;
        constexpr allocator &operator=(const allocator &) = default;

        _RTCPP_NODISCARD constexpr _Ty *
        allocate(
            size_t _Count)
        {
            static_assert(sizeof(_Ty) > 0, "allocator of an incomplete type");

            if (_Count > static_cast<size_t>(-1) / sizeof(_Ty))
                _Rt_throw_bad_array_new_length();

            /* operator new may be called during constant evaluation only from allocator::allocate itself */
            if (is_constant_evaluated())
                return static_cast<_Ty *>(::operator new(_Count * sizeof(_Ty)));
            return static_cast<_Ty *>(_Rt_allocate_bytes<alignof(_Ty)>(_Count * sizeof(_Ty)));
        }

        _RTCPP_NODISCARD constexpr allocation_result<_Ty *>
        allocate_at_least(
            size_t _Count)
        {
            return { allocate(_Count), _Count };
        }

        constexpr void
        deallocate(
            _Ty *_Block,
            size_t _Count)
        {
            if (is_constant_evaluated())
            {
                ::operator delete(_Block);
                return;
            }
            _Rt_deallocate_bytes<alignof(_Ty)>(_Block, _Count * sizeof(_Ty));
        }

        template <class _Other>
        _RTCPP_NODISCARD friend constexpr bool
        operator==(
            const allocator &,
            const allocator<_Other> &) noexcept
        {
            return true;
        }
    };

    /* allocator_traits takes each member from the allocator when present, otherwise the standard default */

    template <class _Alloc, class _Default, class = void>
    struct _Rt_alloc_pointer { using type = _Default; };
    template <class _Alloc, class _Default>
    struct _Rt_alloc_pointer<_Alloc, _Default, void_t<typename _Alloc::pointer>> { using type = typename _Alloc::pointer; };

    template <class _Alloc, class _Pointer, class = void>
    struct _Rt_alloc_const_pointer
    {
        using type = typename pointer_traits<_Pointer>::template rebind<const typename _Alloc::value_type>;
    };
    template <class _Alloc, class _Pointer>
    struct _Rt_alloc_const_pointer<_Alloc, _Pointer, void_t<typename _Alloc::const_pointer>> { using type = typename _Alloc::const_pointer; };

    template <class _Alloc, class _Pointer, class = void>
    struct _Rt_alloc_void_pointer { using type = typename pointer_traits<_Pointer>::template rebind<void>; };
    template <class _Alloc, class _Pointer>
    struct _Rt_alloc_void_pointer<_Alloc, _Pointer, void_t<typename _Alloc::void_pointer>> { using type = typename _Alloc::void_pointer; };

    template <class _Alloc, class _Pointer, class = void>
    struct _Rt_alloc_const_void_pointer { using type = typename pointer_traits<_Pointer>::template rebind<const void>; };
    template <class _Alloc, class _Pointer>
    struct _Rt_alloc_const_void_pointer<_Alloc, _Pointer, void_t<typename _Alloc::const_void_pointer>>
    {
        using type = typename _Alloc::const_void_pointer;
    };

    template <class _Alloc, class _Pointer, class = void>
    struct _Rt_alloc_difference { using type = typename pointer_traits<_Pointer>::difference_type; };
    template <class _Alloc, class _Pointer>
    struct _Rt_alloc_difference<_Alloc, _Pointer, void_t<typename _Alloc::difference_type>> { using type = typename _Alloc::difference_type; };

    template <class _Alloc, class _Difference, class = void>
    struct _Rt_alloc_size { using type = make_unsigned_t<_Difference>; };
    template <class _Alloc, class _Difference>
    struct _Rt_alloc_size<_Alloc, _Difference, void_t<typename _Alloc::size_type>> { using type = typename _Alloc::size_type; };

    template <class _Alloc, class = void>
    struct _Rt_alloc_pocca { using type = false_type; };
    template <class _Alloc>
    struct _Rt_alloc_pocca<_Alloc, void_t<typename _Alloc::propagate_on_container_copy_assignment>>
    {
        using type = typename _Alloc::propagate_on_container_copy_assignment;
    };

    template <class _Alloc, class = void>
    struct _Rt_alloc_pocma { using type = false_type; };
    template <class _Alloc>
    struct _Rt_alloc_pocma<_Alloc, void_t<typename _Alloc::propagate_on_container_move_assignment>>
    {
        using type = typename _Alloc::propagate_on_container_move_assignment;
    };

    template <class _Alloc, class = void>
    struct _Rt_alloc_pocs { using type = false_type; };
    template <class _Alloc>
    struct _Rt_alloc_pocs<_Alloc, void_t<typename _Alloc::propagate_on_container_swap>>
    {
        using type = typename _Alloc::propagate_on_container_swap;
    };

    template <class _Alloc, class = void>
    struct _Rt_alloc_always_equal { using type = typename is_empty<_Alloc>::type; };
    template <class _Alloc>
    struct _Rt_alloc_always_equal<_Alloc, void_t<typename _Alloc::is_always_equal>> { using type = typename _Alloc::is_always_equal; };

    template <class _Alloc, class _Other, class = void>
    struct _Rt_alloc_rebind {};

    template <template <class, class...> class _Template, class _First, class... _Rest, class _Other>
    struct _Rt_alloc_rebind<_Template<_First, _Rest...>, _Other, void>
    {
        using type = _Template<_Other, _Rest...>;
    };

    template <class _Alloc, class _Other>
    struct _Rt_alloc_rebind<_Alloc, _Other, void_t<typename _Alloc::template rebind<_Other>::other>>
    {
        using type = typename _Alloc::template rebind<_Other>::other;
    };

    template <class _Alloc>
    struct allocator_traits
    {
        using allocator_type = _Alloc;
        using value_type = typename _Alloc::value_type;
        using pointer = typename _Rt_alloc_pointer<_Alloc, value_type *>::type;
        using const_pointer = typename _Rt_alloc_const_pointer<_Alloc, pointer>::type;
        using void_pointer = typename _Rt_alloc_void_pointer<_Alloc, pointer>::type;
        using const_void_pointer = typename _Rt_alloc_const_void_pointer<_Alloc, pointer>::type;
        using difference_type = typename _Rt_alloc_difference<_Alloc, pointer>::type;
        using size_type = typename _Rt_alloc_size<_Alloc, difference_type>::type;
        using propagate_on_container_copy_assignment = typename _Rt_alloc_pocca<_Alloc>::type;
        using propagate_on_container_move_assignment = typename _Rt_alloc_pocma<_Alloc>::type;
        using propagate_on_container_swap = typename _Rt_alloc_pocs<_Alloc>::type;
        using is_always_equal = typename _Rt_alloc_always_equal<_Alloc>::type;

        template <class _Other>
        using rebind_alloc = typename _Rt_alloc_rebind<_Alloc, _Other>::type;

        template <class _Other>
        using rebind_traits = allocator_traits<rebind_alloc<_Other>>;

        _RTCPP_NODISCARD static constexpr pointer
        allocate(
            _Alloc &_Allocator,
            size_type _Count)
        {
            return _Allocator.allocate(_Count);
        }

        _RTCPP_NODISCARD static constexpr pointer
        allocate(
            _Alloc &_Allocator,
            size_type _Count,
            const_void_pointer _Hint)
        {
            if constexpr (requires { _Allocator.allocate(_Count, _Hint); })
                return _Allocator.allocate(_Count, _Hint);
            else
                return _Allocator.allocate(_Count);
        }

        static constexpr void
        deallocate(
            _Alloc &_Allocator,
            pointer _Block,
            size_type _Count)
        {
            _Allocator.deallocate(_Block, _Count);
        }

        template <class _Ty, class... _Args>
        static constexpr void
        construct(
            _Alloc &_Allocator,
            _Ty *_Location,
            _Args &&..._Arguments)
        {
            if constexpr (requires { _Allocator.construct(_Location, static_cast<_Args &&>(_Arguments)...); })
                _Allocator.construct(_Location, static_cast<_Args &&>(_Arguments)...);
            else
                std::construct_at(_Location, static_cast<_Args &&>(_Arguments)...);
        }

        template <class _Ty>
        static constexpr void
        destroy(
            _Alloc &_Allocator,
            _Ty *_Location)
        {
            if constexpr (requires { _Allocator.destroy(_Location); })
                _Allocator.destroy(_Location);
            else
                std::destroy_at(_Location);
        }

        _RTCPP_NODISCARD static constexpr size_type
        max_size(
            const _Alloc &_Allocator) noexcept
        {
            if constexpr (requires { _Allocator.max_size(); })
                return _Allocator.max_size();
            else
                return numeric_limits<size_type>::max() / sizeof(value_type);
        }

        _RTCPP_NODISCARD static constexpr _Alloc
        select_on_container_copy_construction(
            const _Alloc &_Allocator)
        {
            if constexpr (requires { _Allocator.select_on_container_copy_construction(); })
                return _Allocator.select_on_container_copy_construction();
            else
                return _Allocator;
        }
    };

    template <class _Alloc>
    _RTCPP_NODISCARD constexpr allocation_result<typename allocator_traits<_Alloc>::pointer>
    allocate_at_least(
        _Alloc &_Allocator,
        size_t _Count)
    {
        if constexpr (requires { _Allocator.allocate_at_least(_Count); })
            return _Allocator.allocate_at_least(_Count);
        else
            return { _Allocator.allocate(_Count), _Count };
    }

    template <class _Alloc, class _Other>
    using _Rt_rebind_alloc_t = typename allocator_traits<_Alloc>::template rebind_alloc<_Other>;

    /* Containers swap or propagate allocators according to these */
    template <class _Alloc>
    constexpr void
    _Rt_propagate_on_copy(
        _Alloc &_Target,
        const _Alloc &_Source) noexcept
    {
        if constexpr (allocator_traits<_Alloc>::propagate_on_container_copy_assignment::value)
            _Target = _Source;
    }

    template <class _Alloc>
    constexpr void
    _Rt_propagate_on_move(
        _Alloc &_Target,
        _Alloc &_Source) noexcept
    {
        if constexpr (allocator_traits<_Alloc>::propagate_on_container_move_assignment::value)
            _Target = static_cast<_Alloc &&>(_Source);
    }

    template <class _Alloc>
    constexpr void
    _Rt_propagate_on_swap(
        _Alloc &_Left,
        _Alloc &_Right) noexcept
    {
        if constexpr (allocator_traits<_Alloc>::propagate_on_container_swap::value)
        {
            using std::swap;
            swap(_Left, _Right);
        }
    }

    /* Destroys and frees an allocation if construction throws */
    template <class _Alloc>
    struct _Rt_allocation_guard
    {
        using _Traits = allocator_traits<_Alloc>;

        _Alloc &_Allocator;
        typename _Traits::pointer _Block;
        typename _Traits::size_type _Count;

        constexpr ~_Rt_allocation_guard()
        {
            if (_Block)
                _Traits::deallocate(_Allocator, _Block, _Count);
        }

        constexpr typename _Traits::pointer
        _Release() noexcept
        {
            auto _Result = _Block;
            _Block = nullptr;
            return _Result;
        }
    };
}

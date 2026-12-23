/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Pieces shared by the node based containers: node creation, node handles and range comparisons
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/allocator.h>
#include <rtcpp/iterator_core.h>
#include <rtcpp/pointer_traits.h>
#include <compare>
#include <utility>

namespace std
{
    /* "Qualifies as an allocator" from the container requirements, used by the deduction guides */
    template <class _Alloc>
    concept _Rt_qualifies_as_allocator = requires(_Alloc &_Allocator) {
        typename _Alloc::value_type;
        _Allocator.allocate(size_t{});
    };

    /* The unordered deduction guides take a hasher only when it is neither integral nor an allocator */
    template <class _Hash>
    concept _Rt_deducible_hasher = !is_integral_v<_Hash> && !_Rt_qualifies_as_allocator<_Hash>;

    /* Key and mapped types the map deduction guides take from an iterator over pairs */
    template <class _Iter>
    using _Rt_assoc_iter_key_t = remove_const_t<typename iterator_traits<_Iter>::value_type::first_type>;

    template <class _Iter>
    using _Rt_assoc_iter_mapped_t = typename iterator_traits<_Iter>::value_type::second_type;

    template <class _Iter>
    using _Rt_assoc_iter_alloc_t = pair<const _Rt_assoc_iter_key_t<_Iter>, _Rt_assoc_iter_mapped_t<_Iter>>;

    /* Nodes keep the element in a union so the node can exist before and after the element does */
    template <class _Node, class _Alloc>
    using _Rt_node_alloc_t = _Rt_rebind_alloc_t<_Alloc, _Node>;

    template <class _Node, class _Alloc>
    _Node *
    _Rt_node_allocate(
        _Alloc &_Allocator)
    {
        using _Node_alloc = _Rt_node_alloc_t<_Node, _Alloc>;
        _Node_alloc _Nodes(_Allocator);
        _Node *_Raw = std::to_address(allocator_traits<_Node_alloc>::allocate(_Nodes, 1));
        ::new (static_cast<void *>(_Raw)) _Node;
        return _Raw;
    }

    template <class _Node, class _Alloc>
    void
    _Rt_node_free(
        _Alloc &_Allocator,
        _Node *_Raw) noexcept
    {
        using _Node_alloc = _Rt_node_alloc_t<_Node, _Alloc>;
        using _Node_pointer = typename allocator_traits<_Node_alloc>::pointer;
        _Node_alloc _Nodes(_Allocator);
        _Raw->~_Node();
        allocator_traits<_Node_alloc>::deallocate(_Nodes, pointer_traits<_Node_pointer>::pointer_to(*_Raw), 1);
    }

    template <class _Node, class _Alloc, class... _Args>
    _Node *
    _Rt_node_create(
        _Alloc &_Allocator,
        _Args &&..._Arguments)
    {
        _Node *_Raw = std::_Rt_node_allocate<_Node>(_Allocator);
        _RTCPP_TRY
        {
            allocator_traits<_Alloc>::construct(_Allocator, std::addressof(_Raw->_Item), static_cast<_Args &&>(_Arguments)...);
        }
        _RTCPP_CATCH_ALL
        {
            std::_Rt_node_free(_Allocator, _Raw);
            _RTCPP_RETHROW;
        }
        return _Raw;
    }

    template <class _Node, class _Alloc>
    void
    _Rt_node_destroy(
        _Alloc &_Allocator,
        _Node *_Raw) noexcept
    {
        allocator_traits<_Alloc>::destroy(_Allocator, std::addressof(_Raw->_Item));
        std::_Rt_node_free(_Allocator, _Raw);
    }

    /* Frees a node that is not linked anywhere yet if the caller leaves early */
    template <class _Node, class _Alloc>
    struct _Rt_node_guard
    {
        _Alloc &_Allocator;
        _Node *_Raw;

        ~_Rt_node_guard()
        {
            if (_Raw)
                std::_Rt_node_destroy(_Allocator, _Raw);
        }

        _Node *
        _Release() noexcept
        {
            _Node *_Result = _Raw;
            _Raw = nullptr;
            return _Result;
        }
    };

    /* Node handles from [container.node] */

    struct _Rt_node_handle_tag
    {
    };

    template <class _Node, class _Alloc>
    class _Rt_node_handle_base
    {
        using _Alloc_traits = allocator_traits<_Alloc>;

    public:
        using allocator_type = _Alloc;

        constexpr _Rt_node_handle_base() noexcept : _Node_ptr(nullptr)
        {
        }

        _Rt_node_handle_base(
            _Rt_node_handle_tag,
            _Node *_Raw,
            const _Alloc &_Allocator) noexcept : _Node_ptr(_Raw)
        {
            ::new (static_cast<void *>(std::addressof(_Allocator_slot))) _Alloc(_Allocator);
        }

        _Rt_node_handle_base(
            _Rt_node_handle_base &&_Other) noexcept : _Node_ptr(nullptr)
        {
            if (_Other._Node_ptr)
                _Take(_Other);
        }

        _Rt_node_handle_base &
        operator=(
            _Rt_node_handle_base &&_Other) noexcept
        {
            if (this == std::addressof(_Other))
                return *this;

            if (_Node_ptr)
            {
                std::_Rt_node_destroy(_Allocator_slot, _Node_ptr);
                if (_Other._Node_ptr)
                {
                    /* Without propagation the precondition says the allocators are already equal */
                    if constexpr (_Alloc_traits::propagate_on_container_move_assignment::value)
                        _Allocator_slot = static_cast<_Alloc &&>(_Other._Allocator_slot);
                    _Node_ptr = _Other._Node_ptr;
                    _Other._Clear();
                    return *this;
                }
                _Clear();
                return *this;
            }

            if (_Other._Node_ptr)
                _Take(_Other);
            return *this;
        }

        ~_Rt_node_handle_base()
        {
            if (_Node_ptr)
            {
                std::_Rt_node_destroy(_Allocator_slot, _Node_ptr);
                _Allocator_slot.~_Alloc();
            }
        }

        _RTCPP_NODISCARD allocator_type get_allocator() const { return _Allocator_slot; }
        explicit operator bool() const noexcept { return _Node_ptr != nullptr; }
        _RTCPP_NODISCARD bool empty() const noexcept { return _Node_ptr == nullptr; }

        /* Container side access */
        _Node *_Rt_node() const noexcept { return _Node_ptr; }

        _Node *
        _Rt_release() noexcept
        {
            _Node *_Result = _Node_ptr;
            _Clear();
            return _Result;
        }

    protected:
        void
        _Swap(
            _Rt_node_handle_base &_Other) noexcept(_Alloc_traits::propagate_on_container_swap::value ||
                                                   _Alloc_traits::is_always_equal::value)
        {
            if (_Node_ptr && _Other._Node_ptr)
            {
                if constexpr (_Alloc_traits::propagate_on_container_swap::value)
                {
                    using std::swap;
                    swap(_Allocator_slot, _Other._Allocator_slot);
                }
                _Node *_Temp = _Node_ptr;
                _Node_ptr = _Other._Node_ptr;
                _Other._Node_ptr = _Temp;
            }
            else if (_Node_ptr)
            {
                _Other._Take(*this);
            }
            else if (_Other._Node_ptr)
            {
                _Take(_Other);
            }
        }

        _Node *_Node_ptr;

    private:
        /* The allocator is alive exactly while a node is held */
        void
        _Take(
            _Rt_node_handle_base &_Other) noexcept
        {
            ::new (static_cast<void *>(std::addressof(_Allocator_slot))) _Alloc(static_cast<_Alloc &&>(_Other._Allocator_slot));
            _Node_ptr = _Other._Node_ptr;
            _Other._Clear();
        }

        void
        _Clear() noexcept
        {
            _Allocator_slot.~_Alloc();
            _Node_ptr = nullptr;
        }

        union
        {
            _Alloc _Allocator_slot;
        };
    };

    template <class _Node, class _Alloc, class _Value>
    class _Rt_set_node_handle : public _Rt_node_handle_base<_Node, _Alloc>
    {
        using _Base = _Rt_node_handle_base<_Node, _Alloc>;

    public:
        using value_type = _Value;

        using _Base::_Base;
        constexpr _Rt_set_node_handle() noexcept = default;
        _Rt_set_node_handle(_Rt_set_node_handle &&) noexcept = default;
        _Rt_set_node_handle &operator=(_Rt_set_node_handle &&) noexcept = default;

        _RTCPP_NODISCARD value_type &value() const { return this->_Node_ptr->_Item; }

        void
        swap(
            _Rt_set_node_handle &_Other) noexcept(noexcept(_Other._Swap(_Other)))
        {
            this->_Swap(_Other);
        }

        friend void
        swap(
            _Rt_set_node_handle &_Left,
            _Rt_set_node_handle &_Right) noexcept(noexcept(_Left.swap(_Right)))
        {
            _Left.swap(_Right);
        }
    };

    template <class _Node, class _Alloc, class _Key, class _Mapped>
    class _Rt_map_node_handle : public _Rt_node_handle_base<_Node, _Alloc>
    {
        using _Base = _Rt_node_handle_base<_Node, _Alloc>;

    public:
        using key_type = _Key;
        using mapped_type = _Mapped;

        using _Base::_Base;
        constexpr _Rt_map_node_handle() noexcept = default;
        _Rt_map_node_handle(_Rt_map_node_handle &&) noexcept = default;
        _Rt_map_node_handle &operator=(_Rt_map_node_handle &&) noexcept = default;

        /* The node owns the pair, so handing out the key as mutable is how the standard specifies it */
        _RTCPP_NODISCARD key_type &key() const { return const_cast<key_type &>(this->_Node_ptr->_Item.first); }
        _RTCPP_NODISCARD mapped_type &mapped() const { return this->_Node_ptr->_Item.second; }

        void
        swap(
            _Rt_map_node_handle &_Other) noexcept(noexcept(_Other._Swap(_Other)))
        {
            this->_Swap(_Other);
        }

        friend void
        swap(
            _Rt_map_node_handle &_Left,
            _Rt_map_node_handle &_Right) noexcept(noexcept(_Left.swap(_Right)))
        {
            _Left.swap(_Right);
        }
    };

    template <class _Iter, class _Node_type>
    struct _Rt_insert_return
    {
        _Iter position;
        bool inserted;
        _Node_type node;
    };

    /* Element by element comparisons for the container operators */
    template <class _Iter1, class _Iter2>
    _RTCPP_NODISCARD bool
    _Rt_ranges_equal(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2)
    {
        for (; _First1 != _Last1 && _First2 != _Last2; ++_First1, (void)++_First2)
        {
            if (!(*_First1 == *_First2))
                return false;
        }
        return _First1 == _Last1 && _First2 == _Last2;
    }

    template <class _Iter1, class _Iter2>
    _RTCPP_NODISCARD _Rt_synth_three_way_result<typename iterator_traits<_Iter1>::value_type, typename iterator_traits<_Iter2>::value_type>
    _Rt_ranges_three_way(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2)
    {
        for (; _First1 != _Last1 && _First2 != _Last2; ++_First1, (void)++_First2)
        {
            if (auto _Order = _Rt_synth_three_way(*_First1, *_First2); _Order != 0)
                return _Order;
        }
        if (_First1 != _Last1)
            return strong_ordering::greater;
        if (_First2 != _Last2)
            return strong_ordering::less;
        return strong_ordering::equal;
    }

    template <class _Container, class _Predicate>
    typename _Container::size_type
    _Rt_erase_nodes_if(
        _Container &_Target,
        _Predicate &_Remove)
    {
        const auto _Before = _Target.size();
        for (auto _Where = _Target.begin(); _Where != _Target.end();)
        {
            if (_Remove(*_Where))
                _Where = _Target.erase(_Where);
            else
                ++_Where;
        }
        return _Before - _Target.size();
    }
}

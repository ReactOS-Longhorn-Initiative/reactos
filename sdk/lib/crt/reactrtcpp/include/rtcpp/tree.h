/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Red-black tree shared by map, multimap, set and multiset
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/allocator.h>
#include <rtcpp/node_container.h>
#include <rtcpp/throw.h>
#include <compare>
#include <initializer_list>
#include <iterator>
#include <tuple>
#include <utility>

namespace std
{
    /*
     * The head link doubles as end(). Its parent is the root, its left is the smallest node and its
     * right is the largest; in an empty tree both point back at the head and the root is null.
     */
    struct _Rt_tree_link
    {
        _Rt_tree_link *_Parent;
        _Rt_tree_link *_Left;
        _Rt_tree_link *_Right;
        bool _Red;
        bool _Is_head;
    };

    template <class _Value>
    struct _Rt_tree_node : _Rt_tree_link
    {
        _Rt_tree_node() noexcept
        {
        }

        ~_Rt_tree_node()
        {
        }

        union
        {
            _Value _Item;
        };
    };

    inline _Rt_tree_link *
    _Rt_tree_min(
        _Rt_tree_link *_Node) noexcept
    {
        while (_Node->_Left)
            _Node = _Node->_Left;
        return _Node;
    }

    inline _Rt_tree_link *
    _Rt_tree_max(
        _Rt_tree_link *_Node) noexcept
    {
        while (_Node->_Right)
            _Node = _Node->_Right;
        return _Node;
    }

    inline _Rt_tree_link *
    _Rt_tree_next(
        _Rt_tree_link *_Node) noexcept
    {
        if (_Node->_Right)
            return std::_Rt_tree_min(_Node->_Right);

        _Rt_tree_link *_Up = _Node->_Parent;
        while (!_Up->_Is_head && _Node == _Up->_Right)
        {
            _Node = _Up;
            _Up = _Up->_Parent;
        }
        return _Up;
    }

    inline _Rt_tree_link *
    _Rt_tree_prev(
        _Rt_tree_link *_Node) noexcept
    {
        if (_Node->_Is_head)
            return _Node->_Right;
        if (_Node->_Left)
            return std::_Rt_tree_max(_Node->_Left);

        _Rt_tree_link *_Up = _Node->_Parent;
        while (!_Up->_Is_head && _Node == _Up->_Left)
        {
            _Node = _Up;
            _Up = _Up->_Parent;
        }
        return _Up;
    }

    /* Points whatever referenced _Old (a child slot or the head's root slot) at _New */
    inline void
    _Rt_tree_replace_child(
        _Rt_tree_link *_Parent,
        _Rt_tree_link *_Old,
        _Rt_tree_link *_New) noexcept
    {
        if (_Parent->_Is_head)
            _Parent->_Parent = _New;
        else if (_Parent->_Left == _Old)
            _Parent->_Left = _New;
        else
            _Parent->_Right = _New;
    }

    inline void
    _Rt_tree_rotate_left(
        _Rt_tree_link *_Node) noexcept
    {
        _Rt_tree_link *_Pivot = _Node->_Right;

        _Node->_Right = _Pivot->_Left;
        if (_Pivot->_Left)
            _Pivot->_Left->_Parent = _Node;
        _Pivot->_Parent = _Node->_Parent;
        std::_Rt_tree_replace_child(_Node->_Parent, _Node, _Pivot);
        _Pivot->_Left = _Node;
        _Node->_Parent = _Pivot;
    }

    inline void
    _Rt_tree_rotate_right(
        _Rt_tree_link *_Node) noexcept
    {
        _Rt_tree_link *_Pivot = _Node->_Left;

        _Node->_Left = _Pivot->_Right;
        if (_Pivot->_Right)
            _Pivot->_Right->_Parent = _Node;
        _Pivot->_Parent = _Node->_Parent;
        std::_Rt_tree_replace_child(_Node->_Parent, _Node, _Pivot);
        _Pivot->_Right = _Node;
        _Node->_Parent = _Pivot;
    }

    inline bool
    _Rt_tree_is_red(
        const _Rt_tree_link *_Node) noexcept
    {
        return _Node && _Node->_Red;
    }

    /* Attaches a fresh node below _Parent (the head for an empty tree), then restores the colors */
    inline void
    _Rt_tree_attach(
        _Rt_tree_link *_Head,
        _Rt_tree_link *_Parent,
        bool _As_left,
        _Rt_tree_link *_Node) noexcept
    {
        _Node->_Parent = _Parent;
        _Node->_Left = nullptr;
        _Node->_Right = nullptr;
        _Node->_Red = true;
        _Node->_Is_head = false;

        if (_Parent == _Head)
        {
            _Head->_Parent = _Node;
            _Head->_Left = _Node;
            _Head->_Right = _Node;
        }
        else if (_As_left)
        {
            _Parent->_Left = _Node;
            if (_Head->_Left == _Parent)
                _Head->_Left = _Node;
        }
        else
        {
            _Parent->_Right = _Node;
            if (_Head->_Right == _Parent)
                _Head->_Right = _Node;
        }

        /* A red parent is never the root, so the grandparent below is a real node */
        while (_Node->_Parent->_Red)
        {
            _Rt_tree_link *_Up = _Node->_Parent;
            _Rt_tree_link *_Grand = _Up->_Parent;

            if (_Up == _Grand->_Left)
            {
                _Rt_tree_link *_Uncle = _Grand->_Right;
                if (std::_Rt_tree_is_red(_Uncle))
                {
                    _Up->_Red = false;
                    _Uncle->_Red = false;
                    _Grand->_Red = true;
                    _Node = _Grand;
                    continue;
                }
                if (_Node == _Up->_Right)
                {
                    std::_Rt_tree_rotate_left(_Up);
                    _Node = _Up;
                    _Up = _Node->_Parent;
                }
                _Up->_Red = false;
                _Grand->_Red = true;
                std::_Rt_tree_rotate_right(_Grand);
            }
            else
            {
                _Rt_tree_link *_Uncle = _Grand->_Left;
                if (std::_Rt_tree_is_red(_Uncle))
                {
                    _Up->_Red = false;
                    _Uncle->_Red = false;
                    _Grand->_Red = true;
                    _Node = _Grand;
                    continue;
                }
                if (_Node == _Up->_Left)
                {
                    std::_Rt_tree_rotate_right(_Up);
                    _Node = _Up;
                    _Up = _Node->_Parent;
                }
                _Up->_Red = false;
                _Grand->_Red = true;
                std::_Rt_tree_rotate_left(_Grand);
            }
        }
        _Head->_Parent->_Red = false;
    }

    /* Puts _Replacement (possibly null) where _Node was in the tree */
    inline void
    _Rt_tree_transplant(
        _Rt_tree_link *_Node,
        _Rt_tree_link *_Replacement) noexcept
    {
        std::_Rt_tree_replace_child(_Node->_Parent, _Node, _Replacement);
        if (_Replacement)
            _Replacement->_Parent = _Node->_Parent;
    }

    /* Unlinks _Node and rebalances; nodes are moved rather than values, so other iterators stay valid */
    inline void
    _Rt_tree_detach(
        _Rt_tree_link *_Head,
        _Rt_tree_link *_Node) noexcept
    {
        if (_Head->_Left == _Node)
            _Head->_Left = _Node->_Right ? std::_Rt_tree_min(_Node->_Right) : _Node->_Parent;
        if (_Head->_Right == _Node)
            _Head->_Right = _Node->_Left ? std::_Rt_tree_max(_Node->_Left) : _Node->_Parent;

        _Rt_tree_link *_Fill;
        _Rt_tree_link *_Fill_parent;
        bool _Removed_black;

        if (!_Node->_Left || !_Node->_Right)
        {
            _Fill = _Node->_Left ? _Node->_Left : _Node->_Right;
            _Fill_parent = _Node->_Parent;
            _Removed_black = !_Node->_Red;
            std::_Rt_tree_transplant(_Node, _Fill);
        }
        else
        {
            /* Two children: the successor takes the node's place and color */
            _Rt_tree_link *_Next = std::_Rt_tree_min(_Node->_Right);
            _Removed_black = !_Next->_Red;
            _Fill = _Next->_Right;

            if (_Next->_Parent == _Node)
            {
                _Fill_parent = _Next;
            }
            else
            {
                _Fill_parent = _Next->_Parent;
                std::_Rt_tree_transplant(_Next, _Next->_Right);
                _Next->_Right = _Node->_Right;
                _Next->_Right->_Parent = _Next;
            }
            std::_Rt_tree_transplant(_Node, _Next);
            _Next->_Left = _Node->_Left;
            _Next->_Left->_Parent = _Next;
            _Next->_Red = _Node->_Red;
        }

        if (!_Removed_black)
            return;

        /* _Fill carries an extra black; push it up or resolve it with rotations */
        while (_Fill != _Head->_Parent && !std::_Rt_tree_is_red(_Fill))
        {
            if (_Fill == _Fill_parent->_Left)
            {
                _Rt_tree_link *_Sibling = _Fill_parent->_Right;
                if (_Sibling->_Red)
                {
                    _Sibling->_Red = false;
                    _Fill_parent->_Red = true;
                    std::_Rt_tree_rotate_left(_Fill_parent);
                    _Sibling = _Fill_parent->_Right;
                }
                if (!std::_Rt_tree_is_red(_Sibling->_Left) && !std::_Rt_tree_is_red(_Sibling->_Right))
                {
                    _Sibling->_Red = true;
                    _Fill = _Fill_parent;
                    _Fill_parent = _Fill->_Parent;
                    continue;
                }
                if (!std::_Rt_tree_is_red(_Sibling->_Right))
                {
                    _Sibling->_Left->_Red = false;
                    _Sibling->_Red = true;
                    std::_Rt_tree_rotate_right(_Sibling);
                    _Sibling = _Fill_parent->_Right;
                }
                _Sibling->_Red = _Fill_parent->_Red;
                _Fill_parent->_Red = false;
                _Sibling->_Right->_Red = false;
                std::_Rt_tree_rotate_left(_Fill_parent);
            }
            else
            {
                _Rt_tree_link *_Sibling = _Fill_parent->_Left;
                if (_Sibling->_Red)
                {
                    _Sibling->_Red = false;
                    _Fill_parent->_Red = true;
                    std::_Rt_tree_rotate_right(_Fill_parent);
                    _Sibling = _Fill_parent->_Left;
                }
                if (!std::_Rt_tree_is_red(_Sibling->_Left) && !std::_Rt_tree_is_red(_Sibling->_Right))
                {
                    _Sibling->_Red = true;
                    _Fill = _Fill_parent;
                    _Fill_parent = _Fill->_Parent;
                    continue;
                }
                if (!std::_Rt_tree_is_red(_Sibling->_Left))
                {
                    _Sibling->_Right->_Red = false;
                    _Sibling->_Red = true;
                    std::_Rt_tree_rotate_left(_Sibling);
                    _Sibling = _Fill_parent->_Left;
                }
                _Sibling->_Red = _Fill_parent->_Red;
                _Fill_parent->_Red = false;
                _Sibling->_Left->_Red = false;
                std::_Rt_tree_rotate_right(_Fill_parent);
            }
            _Fill = _Head->_Parent;
            break;
        }
        if (_Fill)
            _Fill->_Red = false;
    }

    /* Black height of a subtree, or -1 when a red-black or link invariant is broken */
    inline int
    _Rt_tree_check_subtree(
        const _Rt_tree_link *_Node,
        const _Rt_tree_link *_Parent) noexcept
    {
        if (!_Node)
            return 1;
        if (_Node->_Parent != _Parent || _Node->_Is_head)
            return -1;
        if (_Node->_Red && (std::_Rt_tree_is_red(_Node->_Left) || std::_Rt_tree_is_red(_Node->_Right)))
            return -1;

        const int _Left = std::_Rt_tree_check_subtree(_Node->_Left, _Node);
        const int _Right = std::_Rt_tree_check_subtree(_Node->_Right, _Node);
        if (_Left < 0 || _Left != _Right)
            return -1;
        return _Left + (_Node->_Red ? 0 : 1);
    }

    template <class _Value, bool _Const, bool _Always_const>
    class _Rt_tree_iterator
    {
        template <class, bool, bool>
        friend class _Rt_tree_iterator;

        template <class>
        friend class _Rt_tree;

        using _Elem = conditional_t<_Const || _Always_const, const _Value, _Value>;

    public:
        using iterator_category = bidirectional_iterator_tag;
        using value_type = _Value;
        using difference_type = ptrdiff_t;
        using pointer = _Elem *;
        using reference = _Elem &;

        _Rt_tree_iterator() noexcept : _Link(nullptr)
        {
        }

        explicit _Rt_tree_iterator(
            const _Rt_tree_link *_Where) noexcept : _Link(const_cast<_Rt_tree_link *>(_Where))
        {
        }

        template <bool _Other_const>
            requires(_Const && !_Other_const)
        _Rt_tree_iterator(
            const _Rt_tree_iterator<_Value, _Other_const, _Always_const> &_Other) noexcept : _Link(_Other._Link)
        {
        }

        _RTCPP_NODISCARD reference operator*() const noexcept { return static_cast<_Rt_tree_node<_Value> *>(_Link)->_Item; }
        _RTCPP_NODISCARD pointer operator->() const noexcept { return std::addressof(**this); }

        _Rt_tree_iterator &
        operator++() noexcept
        {
            _Link = std::_Rt_tree_next(_Link);
            return *this;
        }

        _Rt_tree_iterator
        operator++(int) noexcept
        {
            _Rt_tree_iterator _Old = *this;
            _Link = std::_Rt_tree_next(_Link);
            return _Old;
        }

        _Rt_tree_iterator &
        operator--() noexcept
        {
            _Link = std::_Rt_tree_prev(_Link);
            return *this;
        }

        _Rt_tree_iterator
        operator--(int) noexcept
        {
            _Rt_tree_iterator _Old = *this;
            _Link = std::_Rt_tree_prev(_Link);
            return _Old;
        }

        _RTCPP_NODISCARD friend bool
        operator==(
            const _Rt_tree_iterator &_Left,
            const _Rt_tree_iterator &_Right) noexcept
        {
            return _Left._Link == _Right._Link;
        }

        _Rt_tree_link *_Rt_link() const noexcept { return _Link; }

    private:
        _Rt_tree_link *_Link;
    };

    /*
     * _Traits names key_type, value_type, key_compare, allocator_type, _Multi, _Is_set and
     * _Key_of(value). The public members here are the ones map, multimap, set and multiset share.
     */
    template <class _Traits>
    class _Rt_tree
    {
        template <class>
        friend class _Rt_tree;

    public:
        using key_type = typename _Traits::key_type;
        using value_type = typename _Traits::value_type;
        using key_compare = typename _Traits::key_compare;
        using allocator_type = typename _Traits::allocator_type;
        using size_type = typename allocator_traits<allocator_type>::size_type;
        using difference_type = typename allocator_traits<allocator_type>::difference_type;
        using reference = value_type &;
        using const_reference = const value_type &;
        using pointer = typename allocator_traits<allocator_type>::pointer;
        using const_pointer = typename allocator_traits<allocator_type>::const_pointer;
        using iterator = _Rt_tree_iterator<value_type, false, _Traits::_Is_set>;
        using const_iterator = _Rt_tree_iterator<value_type, true, _Traits::_Is_set>;
        using reverse_iterator = std::reverse_iterator<iterator>;
        using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    protected:
        using _Node = _Rt_tree_node<value_type>;
        using _Alloc_traits = allocator_traits<allocator_type>;

        static_assert(is_same_v<typename _Alloc_traits::value_type, value_type>, "the allocator must allocate the value type");

        template <class _Ty>
        static constexpr bool _Transparent = requires { typename key_compare::is_transparent; };

        /* Where a new node goes: below _Parent on the given side, unless _Found names an equal key */
        struct _Slot
        {
            _Rt_tree_link *_Parent;
            bool _Left;
            _Rt_tree_link *_Found;
        };

        _Rt_tree() noexcept(is_nothrow_default_constructible_v<key_compare> && is_nothrow_default_constructible_v<allocator_type>)
            : _Compare(), _Allocator()
        {
            _Reset_head();
        }

        _Rt_tree(
            const key_compare &_Comp,
            const allocator_type &_Alloc) : _Compare(_Comp), _Allocator(_Alloc)
        {
            _Reset_head();
        }

        _Rt_tree(
            const _Rt_tree &_Other,
            const allocator_type &_Alloc) : _Compare(_Other._Compare), _Allocator(_Alloc)
        {
            _Reset_head();
            _Copy_from(_Other, false_type{});
        }

        _Rt_tree(
            _Rt_tree &&_Other) noexcept(is_nothrow_move_constructible_v<key_compare>)
            : _Compare(static_cast<key_compare &&>(_Other._Compare)), _Allocator(static_cast<allocator_type &&>(_Other._Allocator))
        {
            _Reset_head();
            _Steal(_Other);
        }

        _Rt_tree(
            _Rt_tree &&_Other,
            const allocator_type &_Alloc) : _Compare(_Other._Compare), _Allocator(_Alloc)
        {
            _Reset_head();
            if constexpr (!_Alloc_traits::is_always_equal::value)
            {
                if (_Allocator != _Other._Allocator)
                {
                    _Copy_from(_Other, true_type{});
                    return;
                }
            }
            _Steal(_Other);
        }

        ~_Rt_tree()
        {
            _Destroy_subtree(_Head._Parent);
        }

        void
        _Copy_assign(
            const _Rt_tree &_Other)
        {
            if (this == std::addressof(_Other))
                return;

            /* Build the copy first so a throwing element copy leaves this tree untouched */
            if constexpr (_Alloc_traits::propagate_on_container_copy_assignment::value)
            {
                _Rt_tree _Copy(_Other, _Other._Allocator);
                _Compare = _Other._Compare;
                clear();
                _Allocator = _Other._Allocator;
                _Steal(_Copy);
            }
            else
            {
                _Rt_tree _Copy(_Other, _Allocator);
                _Compare = _Other._Compare;
                clear();
                _Steal(_Copy);
            }
        }

        void
        _Move_assign(
            _Rt_tree &_Other) noexcept(_Alloc_traits::is_always_equal::value && is_nothrow_move_assignable_v<key_compare>)
        {
            if (this == std::addressof(_Other))
                return;

            if constexpr (!_Alloc_traits::propagate_on_container_move_assignment::value && !_Alloc_traits::is_always_equal::value)
            {
                if (_Allocator != _Other._Allocator)
                {
                    _Rt_tree _Moved(static_cast<_Rt_tree &&>(_Other), _Allocator);
                    clear();
                    _Compare = _Other._Compare;
                    _Steal(_Moved);
                    return;
                }
            }
            clear();
            _Rt_propagate_on_move(_Allocator, _Other._Allocator);
            _Compare = static_cast<key_compare &&>(_Other._Compare);
            _Steal(_Other);
        }

        template <class _Iter>
        void
        _Assign_list(
            _Iter _First,
            _Iter _Last)
        {
            clear();
            for (; _First != _Last; ++_First)
            {
                if constexpr (_Traits::_Multi)
                    _Emplace_multi(*_First);
                else
                    _Emplace_unique(*_First);
            }
        }

        void
        _Swap(
            _Rt_tree &_Other) noexcept(_Alloc_traits::is_always_equal::value && is_nothrow_swappable_v<key_compare>)
        {
            if (this == std::addressof(_Other))
                return;

            using std::swap;
            swap(_Compare, _Other._Compare);
            _Rt_propagate_on_swap(_Allocator, _Other._Allocator);

            _Rt_tree_link _Temp = _Head;
            _Size_type_swap(_Other);
            _Head = _Other._Head;
            _Other._Head = _Temp;
            _Fix_head();
            _Other._Fix_head();
        }

    public:
        /* Iterators */

        _RTCPP_NODISCARD iterator begin() noexcept { return iterator(_Head._Left); }
        _RTCPP_NODISCARD const_iterator begin() const noexcept { return const_iterator(_Head._Left); }
        _RTCPP_NODISCARD iterator end() noexcept { return iterator(&_Head); }
        _RTCPP_NODISCARD const_iterator end() const noexcept { return const_iterator(&_Head); }
        _RTCPP_NODISCARD reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
        _RTCPP_NODISCARD const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
        _RTCPP_NODISCARD reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
        _RTCPP_NODISCARD const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
        _RTCPP_NODISCARD const_iterator cbegin() const noexcept { return begin(); }
        _RTCPP_NODISCARD const_iterator cend() const noexcept { return end(); }
        _RTCPP_NODISCARD const_reverse_iterator crbegin() const noexcept { return rbegin(); }
        _RTCPP_NODISCARD const_reverse_iterator crend() const noexcept { return rend(); }

        /* Capacity */

        _RTCPP_NODISCARD bool empty() const noexcept { return _Size == 0; }
        _RTCPP_NODISCARD size_type size() const noexcept { return _Size; }

        _RTCPP_NODISCARD size_type
        max_size() const noexcept
        {
            using _Node_alloc = _Rt_node_alloc_t<_Node, allocator_type>;
            const _Node_alloc _Nodes(_Allocator);
            const size_type _Limit = allocator_traits<_Node_alloc>::max_size(_Nodes);
            const size_type _Diff_limit = static_cast<size_type>(numeric_limits<difference_type>::max());
            return _Limit < _Diff_limit ? _Limit : _Diff_limit;
        }

        _RTCPP_NODISCARD allocator_type get_allocator() const noexcept { return _Allocator; }
        _RTCPP_NODISCARD key_compare key_comp() const { return _Compare; }

        /* Removal */

        iterator
        erase(
            iterator _Where)
        {
            return _Erase_at(_Where._Link);
        }

        iterator
        erase(
            const_iterator _Where)
        {
            return _Erase_at(_Where._Link);
        }

        size_type
        erase(
            const key_type &_Key)
        {
            return _Erase_key(_Key);
        }

        iterator
        erase(
            const_iterator _First,
            const_iterator _Last)
        {
            if (_First._Link == _Head._Left && _Last._Link == &_Head)
            {
                clear();
                return end();
            }
            while (_First != _Last)
                _First = _Erase_at(_First._Link);
            return iterator(_Last._Link);
        }

        void
        clear() noexcept
        {
            _Destroy_subtree(_Head._Parent);
            _Reset_head();
        }

        /* Lookup */

        _RTCPP_NODISCARD iterator
        find(
            const key_type &_Key)
        {
            return iterator(_Find(_Key));
        }

        _RTCPP_NODISCARD const_iterator
        find(
            const key_type &_Key) const
        {
            return const_iterator(_Find(_Key));
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD iterator
        find(
            const _Other &_Key)
        {
            return iterator(_Find(_Key));
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD const_iterator
        find(
            const _Other &_Key) const
        {
            return const_iterator(_Find(_Key));
        }

        _RTCPP_NODISCARD size_type
        count(
            const key_type &_Key) const
        {
            return _Count(_Key);
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD size_type
        count(
            const _Other &_Key) const
        {
            return _Count(_Key);
        }

        _RTCPP_NODISCARD bool
        contains(
            const key_type &_Key) const
        {
            return _Find(_Key) != &_Head;
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD bool
        contains(
            const _Other &_Key) const
        {
            return _Find(_Key) != &_Head;
        }

        _RTCPP_NODISCARD iterator
        lower_bound(
            const key_type &_Key)
        {
            return iterator(_Lower(_Key));
        }

        _RTCPP_NODISCARD const_iterator
        lower_bound(
            const key_type &_Key) const
        {
            return const_iterator(_Lower(_Key));
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD iterator
        lower_bound(
            const _Other &_Key)
        {
            return iterator(_Lower(_Key));
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD const_iterator
        lower_bound(
            const _Other &_Key) const
        {
            return const_iterator(_Lower(_Key));
        }

        _RTCPP_NODISCARD iterator
        upper_bound(
            const key_type &_Key)
        {
            return iterator(_Upper(_Key));
        }

        _RTCPP_NODISCARD const_iterator
        upper_bound(
            const key_type &_Key) const
        {
            return const_iterator(_Upper(_Key));
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD iterator
        upper_bound(
            const _Other &_Key)
        {
            return iterator(_Upper(_Key));
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD const_iterator
        upper_bound(
            const _Other &_Key) const
        {
            return const_iterator(_Upper(_Key));
        }

        _RTCPP_NODISCARD pair<iterator, iterator>
        equal_range(
            const key_type &_Key)
        {
            return { iterator(_Lower(_Key)), iterator(_Upper(_Key)) };
        }

        _RTCPP_NODISCARD pair<const_iterator, const_iterator>
        equal_range(
            const key_type &_Key) const
        {
            return { const_iterator(_Lower(_Key)), const_iterator(_Upper(_Key)) };
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD pair<iterator, iterator>
        equal_range(
            const _Other &_Key)
        {
            return { iterator(_Lower(_Key)), iterator(_Upper(_Key)) };
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD pair<const_iterator, const_iterator>
        equal_range(
            const _Other &_Key) const
        {
            return { const_iterator(_Lower(_Key)), const_iterator(_Upper(_Key)) };
        }

        /* Checks the red-black and ordering invariants; for tests */
        _RTCPP_NODISCARD bool
        _Rt_check_invariants() const
        {
            const _Rt_tree_link *_Root = _Head._Parent;
            if (!_Root)
                return _Size == 0 && _Head._Left == &_Head && _Head._Right == &_Head;
            if (_Root->_Red || _Root->_Parent != &_Head)
                return false;
            if (std::_Rt_tree_check_subtree(_Root, &_Head) < 0)
                return false;
            if (_Head._Left != std::_Rt_tree_min(_Head._Parent) || _Head._Right != std::_Rt_tree_max(_Head._Parent))
                return false;

            size_type _Count_seen = 0;
            const_iterator _Prev = end();
            for (const_iterator _Where = begin(); _Where != end(); ++_Where)
            {
                if (_Prev != end() && _Compare(_Key_at(_Where._Link), _Key_at(_Prev._Link)))
                    return false;
                if constexpr (!_Traits::_Multi)
                {
                    if (_Prev != end() && !_Compare(_Key_at(_Prev._Link), _Key_at(_Where._Link)))
                        return false;
                }
                _Prev = _Where;
                ++_Count_seen;
            }
            return _Count_seen == _Size;
        }

    protected:
        static const key_type &
        _Key_at(
            const _Rt_tree_link *_Link) noexcept
        {
            return _Traits::_Key_of(static_cast<const _Node *>(_Link)->_Item);
        }

        void
        _Reset_head() noexcept
        {
            _Head._Parent = nullptr;
            _Head._Left = &_Head;
            _Head._Right = &_Head;
            _Head._Red = false;
            _Head._Is_head = true;
            _Size = 0;
        }

        /* After the head was copied from elsewhere, the root must point back at this head */
        void
        _Fix_head() noexcept
        {
            if (_Head._Parent)
            {
                _Head._Parent->_Parent = &_Head;
            }
            else
            {
                _Head._Left = &_Head;
                _Head._Right = &_Head;
            }
        }

        void
        _Size_type_swap(
            _Rt_tree &_Other) noexcept
        {
            const size_type _Temp = _Size;
            _Size = _Other._Size;
            _Other._Size = _Temp;
        }

        /* Takes every node of _Other, which must be empty-able with a compatible allocator */
        void
        _Steal(
            _Rt_tree &_Other) noexcept
        {
            _Head = _Other._Head;
            _Size = _Other._Size;
            _Fix_head();
            _Other._Reset_head();
        }

        void
        _Destroy_subtree(
            _Rt_tree_link *_Link) noexcept
        {
            while (_Link)
            {
                _Destroy_subtree(_Link->_Right);
                _Rt_tree_link *_Left = _Link->_Left;
                std::_Rt_node_destroy(_Allocator, static_cast<_Node *>(_Link));
                _Link = _Left;
            }
        }

        /* Copies the shape and colors of _Other, copying or moving each element */
        template <class _Move>
        void
        _Copy_from(
            const _Rt_tree &_Other,
            _Move)
        {
            if (!_Other._Head._Parent)
                return;

            _RTCPP_TRY
            {
                _Clone_subtree(_Other._Head._Parent, &_Head, &_Head._Parent, _Move{});
            }
            _RTCPP_CATCH_ALL
            {
                _Destroy_subtree(_Head._Parent);
                _Reset_head();
                _RTCPP_RETHROW;
            }
            _Head._Left = std::_Rt_tree_min(_Head._Parent);
            _Head._Right = std::_Rt_tree_max(_Head._Parent);
            _Size = _Other._Size;
        }

        template <class _Move>
        _Rt_tree_link *
        _Clone_one(
            const _Rt_tree_link *_Source,
            _Rt_tree_link *_Parent,
            _Move)
        {
            _Node *_Item_node = static_cast<_Node *>(const_cast<_Rt_tree_link *>(_Source));
            _Node *_Copy;
            if constexpr (_Move::value)
                _Copy = std::_Rt_node_create<_Node>(_Allocator, static_cast<value_type &&>(_Item_node->_Item));
            else
                _Copy = std::_Rt_node_create<_Node>(_Allocator, static_cast<const value_type &>(_Item_node->_Item));
            _Copy->_Parent = _Parent;
            _Copy->_Left = nullptr;
            _Copy->_Right = nullptr;
            _Copy->_Red = _Source->_Red;
            _Copy->_Is_head = false;
            return _Copy;
        }

        /* Recurses on the left and loops on the right; each copy is linked in at once so cleanup finds it */
        template <class _Move>
        void
        _Clone_subtree(
            const _Rt_tree_link *_Source,
            _Rt_tree_link *_Parent,
            _Rt_tree_link **_Slot,
            _Move)
        {
            for (;;)
            {
                _Rt_tree_link *_Copy = _Clone_one(_Source, _Parent, _Move{});
                *_Slot = _Copy;
                if (_Source->_Left)
                    _Clone_subtree(_Source->_Left, _Copy, &_Copy->_Left, _Move{});
                if (!_Source->_Right)
                    return;
                _Source = _Source->_Right;
                _Parent = _Copy;
                _Slot = &_Copy->_Right;
            }
        }

        iterator
        _Erase_at(
            _Rt_tree_link *_Link) noexcept
        {
            _Rt_tree_link *_Next = std::_Rt_tree_next(_Link);
            std::_Rt_tree_detach(&_Head, _Link);
            --_Size;
            std::_Rt_node_destroy(_Allocator, static_cast<_Node *>(_Link));
            return iterator(_Next);
        }

        template <class _Other>
        size_type
        _Erase_key(
            const _Other &_Key)
        {
            _Rt_tree_link *_First = _Lower(_Key);
            _Rt_tree_link *_Last = _Upper(_Key);
            size_type _Removed = 0;
            while (_First != _Last)
            {
                _First = _Erase_at(_First)._Link;
                ++_Removed;
            }
            return _Removed;
        }

        template <class _Other>
        _Rt_tree_link *
        _Lower(
            const _Other &_Key) const
        {
            _Rt_tree_link *_Result = const_cast<_Rt_tree_link *>(&_Head);
            _Rt_tree_link *_Link = _Head._Parent;
            while (_Link)
            {
                if (_Compare(_Key_at(_Link), _Key))
                {
                    _Link = _Link->_Right;
                }
                else
                {
                    _Result = _Link;
                    _Link = _Link->_Left;
                }
            }
            return _Result;
        }

        template <class _Other>
        _Rt_tree_link *
        _Upper(
            const _Other &_Key) const
        {
            _Rt_tree_link *_Result = const_cast<_Rt_tree_link *>(&_Head);
            _Rt_tree_link *_Link = _Head._Parent;
            while (_Link)
            {
                if (_Compare(_Key, _Key_at(_Link)))
                {
                    _Result = _Link;
                    _Link = _Link->_Left;
                }
                else
                {
                    _Link = _Link->_Right;
                }
            }
            return _Result;
        }

        template <class _Other>
        _Rt_tree_link *
        _Find(
            const _Other &_Key) const
        {
            _Rt_tree_link *_Result = _Lower(_Key);
            if (_Result != &_Head && _Compare(_Key, _Key_at(_Result)))
                return const_cast<_Rt_tree_link *>(&_Head);
            return _Result;
        }

        template <class _Other>
        size_type
        _Count(
            const _Other &_Key) const
        {
            if constexpr (_Traits::_Multi || _Transparent<_Other>)
            {
                size_type _Total = 0;
                const _Rt_tree_link *_Last = _Upper(_Key);
                for (const _Rt_tree_link *_Link = _Lower(_Key); _Link != _Last; _Link = std::_Rt_tree_next(const_cast<_Rt_tree_link *>(_Link)))
                    ++_Total;
                return _Total;
            }
            else
            {
                return _Find(_Key) != &_Head ? 1 : 0;
            }
        }

        /* Slot for a unique key, or the node that already holds it */
        template <class _Other>
        _Slot
        _Unique_slot(
            const _Other &_Key) const
        {
            _Rt_tree_link *_Parent = const_cast<_Rt_tree_link *>(&_Head);
            _Rt_tree_link *_Candidate = nullptr;
            bool _Left = true;
            _Rt_tree_link *_Link = _Head._Parent;
            while (_Link)
            {
                _Parent = _Link;
                if (_Compare(_Key_at(_Link), _Key))
                {
                    _Left = false;
                    _Link = _Link->_Right;
                }
                else
                {
                    _Candidate = _Link;
                    _Left = true;
                    _Link = _Link->_Left;
                }
            }
            if (_Candidate && !_Compare(_Key, _Key_at(_Candidate)))
                return { _Parent, _Left, _Candidate };
            return { _Parent, _Left, nullptr };
        }

        /* Slot at the end (or start) of the run of equal keys */
        template <class _Other>
        _Slot
        _Multi_slot(
            const _Other &_Key,
            bool _After_equal) const
        {
            _Rt_tree_link *_Parent = const_cast<_Rt_tree_link *>(&_Head);
            bool _Left = true;
            _Rt_tree_link *_Link = _Head._Parent;
            while (_Link)
            {
                _Parent = _Link;
                _Left = _After_equal ? _Compare(_Key, _Key_at(_Link)) : !_Compare(_Key_at(_Link), _Key);
                _Link = _Left ? _Link->_Left : _Link->_Right;
            }
            return { _Parent, _Left, nullptr };
        }

        /* Slot directly before _Next, whose predecessor is _Prev (or the head) */
        _Slot
        _Slot_before(
            _Rt_tree_link *_Next) noexcept
        {
            if (!_Head._Parent)
                return { &_Head, true, nullptr };
            if (_Next == &_Head)
                return { _Head._Right, false, nullptr };
            if (!_Next->_Left)
                return { _Next, true, nullptr };
            return { std::_Rt_tree_prev(_Next), false, nullptr };
        }

        template <class _Other>
        _Slot
        _Unique_slot_hint(
            _Rt_tree_link *_Hint,
            const _Other &_Key)
        {
            if (_Hint == &_Head)
            {
                if (_Size != 0 && _Compare(_Key_at(_Head._Right), _Key))
                    return { _Head._Right, false, nullptr };
                return _Unique_slot(_Key);
            }
            if (_Compare(_Key, _Key_at(_Hint)))
            {
                if (_Hint == _Head._Left)
                    return { _Hint, true, nullptr };
                _Rt_tree_link *_Before = std::_Rt_tree_prev(_Hint);
                if (_Compare(_Key_at(_Before), _Key))
                    return _Slot_before(_Hint);
                return _Unique_slot(_Key);
            }
            if (_Compare(_Key_at(_Hint), _Key))
            {
                if (_Hint == _Head._Right)
                    return { _Hint, false, nullptr };
                _Rt_tree_link *_After = std::_Rt_tree_next(_Hint);
                if (_Compare(_Key, _Key_at(_After)))
                    return _Slot_before(_After);
                return _Unique_slot(_Key);
            }
            return { nullptr, false, _Hint };
        }

        /* As close as possible before _Hint, per the multi container hint rules */
        template <class _Other>
        _Slot
        _Multi_slot_hint(
            _Rt_tree_link *_Hint,
            const _Other &_Key)
        {
            if (_Hint != &_Head && _Compare(_Key_at(_Hint), _Key))
                return _Multi_slot(_Key, false);
            if (_Hint != _Head._Left && _Compare(_Key, _Key_at(std::_Rt_tree_prev(_Hint))))
                return _Multi_slot(_Key, true);
            return _Slot_before(_Hint);
        }

        iterator
        _Link_at(
            const _Slot &_Where,
            _Node *_New) noexcept
        {
            std::_Rt_tree_attach(&_Head, _Where._Parent, _Where._Left, _New);
            ++_Size;
            return iterator(_New);
        }

        template <class... _Args>
        _Node *
        _Make_node(
            _Args &&..._Arguments)
        {
            return std::_Rt_node_create<_Node>(_Allocator, static_cast<_Args &&>(_Arguments)...);
        }

        void
        _Check_grow()
        {
            if (_Size == max_size())
                _Rt_throw_length_error("tree too long");
        }

        template <class... _Args>
        pair<iterator, bool>
        _Emplace_unique(
            _Args &&..._Arguments)
        {
            /* An argument that already is a value names the key without building a node */
            if constexpr (sizeof...(_Args) == 1 && (is_same_v<remove_cvref_t<_Args>, value_type> && ...))
            {
                const _Slot _Where = _Unique_slot(_Traits::_Key_of(_Arguments...));
                if (_Where._Found)
                    return { iterator(_Where._Found), false };
                _Check_grow();
                return { _Link_at(_Where, _Make_node(static_cast<_Args &&>(_Arguments)...)), true };
            }
            else
            {
                _Rt_node_guard<_Node, allocator_type> _Guard{ _Allocator, _Make_node(static_cast<_Args &&>(_Arguments)...) };
                const _Slot _Where = _Unique_slot(_Traits::_Key_of(_Guard._Raw->_Item));
                if (_Where._Found)
                    return { iterator(_Where._Found), false };
                _Check_grow();
                return { _Link_at(_Where, _Guard._Release()), true };
            }
        }

        template <class... _Args>
        iterator
        _Emplace_unique_hint(
            const_iterator _Hint,
            _Args &&..._Arguments)
        {
            if constexpr (sizeof...(_Args) == 1 && (is_same_v<remove_cvref_t<_Args>, value_type> && ...))
            {
                const _Slot _Where = _Unique_slot_hint(_Hint._Link, _Traits::_Key_of(_Arguments...));
                if (_Where._Found)
                    return iterator(_Where._Found);
                _Check_grow();
                return _Link_at(_Where, _Make_node(static_cast<_Args &&>(_Arguments)...));
            }
            else
            {
                _Rt_node_guard<_Node, allocator_type> _Guard{ _Allocator, _Make_node(static_cast<_Args &&>(_Arguments)...) };
                const _Slot _Where = _Unique_slot_hint(_Hint._Link, _Traits::_Key_of(_Guard._Raw->_Item));
                if (_Where._Found)
                    return iterator(_Where._Found);
                _Check_grow();
                return _Link_at(_Where, _Guard._Release());
            }
        }

        /* try_emplace: the key is looked up before anything is built */
        template <class _Key_arg, class... _Args>
        pair<iterator, bool>
        _Try_emplace(
            _Key_arg &&_Key,
            _Args &&..._Arguments)
        {
            const _Slot _Where = _Unique_slot(_Key);
            if (_Where._Found)
                return { iterator(_Where._Found), false };
            _Check_grow();
            _Node *_New = _Make_node(piecewise_construct, std::forward_as_tuple(static_cast<_Key_arg &&>(_Key)),
                                     std::forward_as_tuple(static_cast<_Args &&>(_Arguments)...));
            return { _Link_at(_Where, _New), true };
        }

        template <class _Key_arg, class... _Args>
        iterator
        _Try_emplace_hint(
            const_iterator _Hint,
            _Key_arg &&_Key,
            _Args &&..._Arguments)
        {
            const _Slot _Where = _Unique_slot_hint(_Hint._Link, _Key);
            if (_Where._Found)
                return iterator(_Where._Found);
            _Check_grow();
            _Node *_New = _Make_node(piecewise_construct, std::forward_as_tuple(static_cast<_Key_arg &&>(_Key)),
                                     std::forward_as_tuple(static_cast<_Args &&>(_Arguments)...));
            return _Link_at(_Where, _New);
        }

        template <class _Key_arg, class _Mapped_arg>
        pair<iterator, bool>
        _Insert_or_assign(
            _Key_arg &&_Key,
            _Mapped_arg &&_Mapped)
        {
            const _Slot _Where = _Unique_slot(_Key);
            if (_Where._Found)
            {
                static_cast<_Node *>(_Where._Found)->_Item.second = static_cast<_Mapped_arg &&>(_Mapped);
                return { iterator(_Where._Found), false };
            }
            _Check_grow();
            _Node *_New = _Make_node(static_cast<_Key_arg &&>(_Key), static_cast<_Mapped_arg &&>(_Mapped));
            return { _Link_at(_Where, _New), true };
        }

        template <class _Key_arg, class _Mapped_arg>
        iterator
        _Insert_or_assign_hint(
            const_iterator _Hint,
            _Key_arg &&_Key,
            _Mapped_arg &&_Mapped)
        {
            const _Slot _Where = _Unique_slot_hint(_Hint._Link, _Key);
            if (_Where._Found)
            {
                static_cast<_Node *>(_Where._Found)->_Item.second = static_cast<_Mapped_arg &&>(_Mapped);
                return iterator(_Where._Found);
            }
            _Check_grow();
            _Node *_New = _Make_node(static_cast<_Key_arg &&>(_Key), static_cast<_Mapped_arg &&>(_Mapped));
            return _Link_at(_Where, _New);
        }

        template <class... _Args>
        iterator
        _Emplace_multi(
            _Args &&..._Arguments)
        {
            _Rt_node_guard<_Node, allocator_type> _Guard{ _Allocator, _Make_node(static_cast<_Args &&>(_Arguments)...) };
            const _Slot _Where = _Multi_slot(_Traits::_Key_of(_Guard._Raw->_Item), true);
            _Check_grow();
            return _Link_at(_Where, _Guard._Release());
        }

        template <class... _Args>
        iterator
        _Emplace_multi_hint(
            const_iterator _Hint,
            _Args &&..._Arguments)
        {
            _Rt_node_guard<_Node, allocator_type> _Guard{ _Allocator, _Make_node(static_cast<_Args &&>(_Arguments)...) };
            const _Slot _Where = _Multi_slot_hint(_Hint._Link, _Traits::_Key_of(_Guard._Raw->_Item));
            _Check_grow();
            return _Link_at(_Where, _Guard._Release());
        }

        /* Node handles */

        template <class _Handle>
        _Handle
        _Extract_at(
            _Rt_tree_link *_Link) noexcept
        {
            std::_Rt_tree_detach(&_Head, _Link);
            --_Size;
            return _Handle(_Rt_node_handle_tag{}, static_cast<_Node *>(_Link), _Allocator);
        }

        template <class _Handle, class _Other>
        _Handle
        _Extract_key(
            const _Other &_Key)
        {
            _Rt_tree_link *_Link = _Find(_Key);
            if (_Link == &_Head)
                return _Handle();
            return _Extract_at<_Handle>(_Link);
        }

        template <class _Handle>
        _Rt_insert_return<iterator, _Handle>
        _Insert_node_unique(
            _Handle &&_Handle_value)
        {
            if (_Handle_value.empty())
                return { end(), false, _Handle() };
            _Node *_Raw = _Handle_value._Rt_node();
            const _Slot _Where = _Unique_slot(_Traits::_Key_of(_Raw->_Item));
            if (_Where._Found)
                return { iterator(_Where._Found), false, static_cast<_Handle &&>(_Handle_value) };
            _Check_grow();
            _Handle_value._Rt_release();
            return { _Link_at(_Where, _Raw), true, _Handle() };
        }

        template <class _Handle>
        iterator
        _Insert_node_unique_hint(
            const_iterator _Hint,
            _Handle &&_Handle_value)
        {
            if (_Handle_value.empty())
                return end();
            _Node *_Raw = _Handle_value._Rt_node();
            const _Slot _Where = _Unique_slot_hint(_Hint._Link, _Traits::_Key_of(_Raw->_Item));
            if (_Where._Found)
                return iterator(_Where._Found);
            _Check_grow();
            _Handle_value._Rt_release();
            return _Link_at(_Where, _Raw);
        }

        template <class _Handle>
        iterator
        _Insert_node_multi(
            _Handle &&_Handle_value)
        {
            if (_Handle_value.empty())
                return end();
            _Node *_Raw = _Handle_value._Rt_node();
            const _Slot _Where = _Multi_slot(_Traits::_Key_of(_Raw->_Item), true);
            _Check_grow();
            _Handle_value._Rt_release();
            return _Link_at(_Where, _Raw);
        }

        template <class _Handle>
        iterator
        _Insert_node_multi_hint(
            const_iterator _Hint,
            _Handle &&_Handle_value)
        {
            if (_Handle_value.empty())
                return end();
            _Node *_Raw = _Handle_value._Rt_node();
            const _Slot _Where = _Multi_slot_hint(_Hint._Link, _Traits::_Key_of(_Raw->_Item));
            _Check_grow();
            _Handle_value._Rt_release();
            return _Link_at(_Where, _Raw);
        }

        /* Moves nodes over from a tree with the same node type; a comparison that throws leaves both valid */
        template <class _Other_traits>
        void
        _Merge(
            _Rt_tree<_Other_traits> &_Source)
        {
            if (static_cast<void *>(this) == static_cast<void *>(std::addressof(_Source)))
                return;

            _Rt_tree_link *_Link = _Source._Head._Left;
            while (_Link != &_Source._Head)
            {
                _Rt_tree_link *_Next = std::_Rt_tree_next(_Link);
                _Slot _Where;
                if constexpr (_Traits::_Multi)
                {
                    _Where = _Multi_slot(_Key_at(_Link), true);
                }
                else
                {
                    _Where = _Unique_slot(_Key_at(_Link));
                    if (_Where._Found)
                    {
                        _Link = _Next;
                        continue;
                    }
                }
                _Check_grow();
                std::_Rt_tree_detach(&_Source._Head, _Link);
                --_Source._Size;
                _Link_at(_Where, static_cast<_Node *>(_Link));
                _Link = _Next;
            }
        }

        _Rt_tree_link _Head;
        size_type _Size;
        _RTCPP_NO_UNIQUE_ADDRESS key_compare _Compare;
        _RTCPP_NO_UNIQUE_ADDRESS allocator_type _Allocator;
    };
}

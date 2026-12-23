/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Separate chaining hash table shared by the unordered containers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/allocator.h>
#include <rtcpp/node_container.h>
#include <rtcpp/throw.h>
#include <initializer_list>
#include <iterator>
#include <tuple>
#include <utility>

namespace std
{
    /*
     * Every node sits on one circular doubly linked list through the table's end link, and the nodes
     * of a bucket are contiguous on it. A bucket slot points at its first node, or is null. Nodes keep
     * their hash, so rehashing relinks nodes without calling the hasher and never moves an element.
     */
    struct _Rt_hash_link
    {
        _Rt_hash_link *_Next;
        _Rt_hash_link *_Prev;
    };

    template <class _Value>
    struct _Rt_hash_node : _Rt_hash_link
    {
        _Rt_hash_node() noexcept
        {
        }

        ~_Rt_hash_node()
        {
        }

        size_t _Hash;
        union
        {
            _Value _Item;
        };
    };

    /* Bucket counts are powers of two; Fibonacci hashing spreads weak hashes over the high bits */
    inline constexpr unsigned _Rt_hash_size_bits = sizeof(size_t) * 8;

    _RTCPP_NODISCARD inline size_t
    _Rt_hash_bucket_of(
        size_t _Hash,
        unsigned _Shift) noexcept
    {
        constexpr size_t _Golden = sizeof(size_t) == 8 ? static_cast<size_t>(0x9E3779B97F4A7C15ULL) : static_cast<size_t>(0x9E3779B9U);
        if (_Shift >= _Rt_hash_size_bits)
            return 0;
        return (_Hash * _Golden) >> _Shift;
    }

    template <class _Value, bool _Const, bool _Always_const>
    class _Rt_hash_iterator
    {
        template <class, bool, bool>
        friend class _Rt_hash_iterator;

        using _Elem = conditional_t<_Const || _Always_const, const _Value, _Value>;

    public:
        using iterator_category = forward_iterator_tag;
        using value_type = _Value;
        using difference_type = ptrdiff_t;
        using pointer = _Elem *;
        using reference = _Elem &;

        _Rt_hash_iterator() noexcept : _Link(nullptr)
        {
        }

        explicit _Rt_hash_iterator(
            const _Rt_hash_link *_Where) noexcept : _Link(const_cast<_Rt_hash_link *>(_Where))
        {
        }

        template <bool _Other_const>
            requires(_Const && !_Other_const)
        _Rt_hash_iterator(
            const _Rt_hash_iterator<_Value, _Other_const, _Always_const> &_Other) noexcept : _Link(_Other._Link)
        {
        }

        _RTCPP_NODISCARD reference operator*() const noexcept { return static_cast<_Rt_hash_node<_Value> *>(_Link)->_Item; }
        _RTCPP_NODISCARD pointer operator->() const noexcept { return std::addressof(**this); }

        _Rt_hash_iterator &
        operator++() noexcept
        {
            _Link = _Link->_Next;
            return *this;
        }

        _Rt_hash_iterator
        operator++(int) noexcept
        {
            _Rt_hash_iterator _Old = *this;
            _Link = _Link->_Next;
            return _Old;
        }

        _RTCPP_NODISCARD friend bool
        operator==(
            const _Rt_hash_iterator &_Left,
            const _Rt_hash_iterator &_Right) noexcept
        {
            return _Left._Link == _Right._Link;
        }

        _Rt_hash_link *_Rt_link() const noexcept { return _Link; }

    private:
        _Rt_hash_link *_Link;
    };

    /* Walks one bucket; the end of every bucket is a null link */
    template <class _Value, bool _Const, bool _Always_const>
    class _Rt_hash_local_iterator
    {
        template <class, bool, bool>
        friend class _Rt_hash_local_iterator;

        using _Elem = conditional_t<_Const || _Always_const, const _Value, _Value>;

    public:
        using iterator_category = forward_iterator_tag;
        using value_type = _Value;
        using difference_type = ptrdiff_t;
        using pointer = _Elem *;
        using reference = _Elem &;

        _Rt_hash_local_iterator() noexcept : _Link(nullptr), _End(nullptr), _Bucket(0), _Shift(0)
        {
        }

        _Rt_hash_local_iterator(
            const _Rt_hash_link *_Where,
            const _Rt_hash_link *_End_link,
            size_t _Bucket_index,
            unsigned _Bucket_shift) noexcept
            : _Link(const_cast<_Rt_hash_link *>(_Where)), _End(_End_link), _Bucket(_Bucket_index), _Shift(_Bucket_shift)
        {
        }

        template <bool _Other_const>
            requires(_Const && !_Other_const)
        _Rt_hash_local_iterator(
            const _Rt_hash_local_iterator<_Value, _Other_const, _Always_const> &_Other) noexcept
            : _Link(_Other._Link), _End(_Other._End), _Bucket(_Other._Bucket), _Shift(_Other._Shift)
        {
        }

        _RTCPP_NODISCARD reference operator*() const noexcept { return static_cast<_Rt_hash_node<_Value> *>(_Link)->_Item; }
        _RTCPP_NODISCARD pointer operator->() const noexcept { return std::addressof(**this); }

        _Rt_hash_local_iterator &
        operator++() noexcept
        {
            _Link = _Link->_Next;
            if (_Link == _End || std::_Rt_hash_bucket_of(static_cast<_Rt_hash_node<_Value> *>(_Link)->_Hash, _Shift) != _Bucket)
                _Link = nullptr;
            return *this;
        }

        _Rt_hash_local_iterator
        operator++(int) noexcept
        {
            _Rt_hash_local_iterator _Old = *this;
            ++*this;
            return _Old;
        }

        _RTCPP_NODISCARD friend bool
        operator==(
            const _Rt_hash_local_iterator &_Left,
            const _Rt_hash_local_iterator &_Right) noexcept
        {
            return _Left._Link == _Right._Link;
        }

    private:
        _Rt_hash_link *_Link;
        const _Rt_hash_link *_End;
        size_t _Bucket;
        unsigned _Shift;
    };

    /*
     * _Traits names key_type, value_type, hasher, key_equal, allocator_type, _Multi, _Is_set and
     * _Key_of(value). The public members are the ones all four unordered containers share.
     */
    template <class _Traits>
    class _Rt_hash_table
    {
        template <class>
        friend class _Rt_hash_table;

    public:
        using key_type = typename _Traits::key_type;
        using value_type = typename _Traits::value_type;
        using hasher = typename _Traits::hasher;
        using key_equal = typename _Traits::key_equal;
        using allocator_type = typename _Traits::allocator_type;
        using size_type = typename allocator_traits<allocator_type>::size_type;
        using difference_type = typename allocator_traits<allocator_type>::difference_type;
        using reference = value_type &;
        using const_reference = const value_type &;
        using pointer = typename allocator_traits<allocator_type>::pointer;
        using const_pointer = typename allocator_traits<allocator_type>::const_pointer;
        using iterator = _Rt_hash_iterator<value_type, false, _Traits::_Is_set>;
        using const_iterator = _Rt_hash_iterator<value_type, true, _Traits::_Is_set>;
        using local_iterator = _Rt_hash_local_iterator<value_type, false, _Traits::_Is_set>;
        using const_local_iterator = _Rt_hash_local_iterator<value_type, true, _Traits::_Is_set>;

    protected:
        using _Node = _Rt_hash_node<value_type>;
        using _Alloc_traits = allocator_traits<allocator_type>;
        using _Bucket_alloc = _Rt_rebind_alloc_t<allocator_type, _Rt_hash_link *>;
        using _Bucket_traits = allocator_traits<_Bucket_alloc>;

        static_assert(is_same_v<typename _Alloc_traits::value_type, value_type>, "the allocator must allocate the value type");

        template <class _Ty>
        static constexpr bool _Transparent = requires {
            typename hasher::is_transparent;
            typename key_equal::is_transparent;
        };

        _Rt_hash_table() noexcept(is_nothrow_default_constructible_v<hasher> && is_nothrow_default_constructible_v<key_equal> &&
                                  is_nothrow_default_constructible_v<allocator_type>)
            : _Hasher(), _Equal(), _Allocator()
        {
            _Reset();
        }

        _Rt_hash_table(
            size_type _Buckets_wanted,
            const hasher &_Hash,
            const key_equal &_Eq,
            const allocator_type &_Alloc) : _Hasher(_Hash), _Equal(_Eq), _Allocator(_Alloc)
        {
            _Reset();
            if (_Buckets_wanted)
                _Rehash_to(_Round_buckets(_Buckets_wanted));
        }

        _Rt_hash_table(
            const _Rt_hash_table &_Other,
            const allocator_type &_Alloc) : _Hasher(_Other._Hasher), _Equal(_Other._Equal), _Allocator(_Alloc)
        {
            _Reset();
            _Max_load = _Other._Max_load;
            _Copy_from(_Other, false_type{});
        }

        _Rt_hash_table(
            _Rt_hash_table &&_Other) noexcept(is_nothrow_move_constructible_v<hasher> && is_nothrow_move_constructible_v<key_equal>)
            : _Hasher(static_cast<hasher &&>(_Other._Hasher)), _Equal(static_cast<key_equal &&>(_Other._Equal)),
              _Allocator(static_cast<allocator_type &&>(_Other._Allocator))
        {
            _Reset();
            _Steal(_Other);
        }

        _Rt_hash_table(
            _Rt_hash_table &&_Other,
            const allocator_type &_Alloc) : _Hasher(_Other._Hasher), _Equal(_Other._Equal), _Allocator(_Alloc)
        {
            _Reset();
            if constexpr (!_Alloc_traits::is_always_equal::value)
            {
                if (_Allocator != _Other._Allocator)
                {
                    _Max_load = _Other._Max_load;
                    _Copy_from(_Other, true_type{});
                    return;
                }
            }
            _Steal(_Other);
        }

        ~_Rt_hash_table()
        {
            _Tidy();
        }

        void
        _Copy_assign(
            const _Rt_hash_table &_Other)
        {
            if (this == std::addressof(_Other))
                return;

            /* Build the copy first so a throwing element copy leaves this table untouched */
            if constexpr (_Alloc_traits::propagate_on_container_copy_assignment::value)
            {
                _Rt_hash_table _Copy(_Other, _Other._Allocator);
                _Hasher = _Other._Hasher;
                _Equal = _Other._Equal;
                _Tidy();
                _Allocator = _Other._Allocator;
                _Steal(_Copy);
            }
            else
            {
                _Rt_hash_table _Copy(_Other, _Allocator);
                _Hasher = _Other._Hasher;
                _Equal = _Other._Equal;
                _Tidy();
                _Steal(_Copy);
            }
        }

        void
        _Move_assign(
            _Rt_hash_table &_Other) noexcept(_Alloc_traits::is_always_equal::value && is_nothrow_move_assignable_v<hasher> &&
                                            is_nothrow_move_assignable_v<key_equal>)
        {
            if (this == std::addressof(_Other))
                return;

            if constexpr (!_Alloc_traits::propagate_on_container_move_assignment::value && !_Alloc_traits::is_always_equal::value)
            {
                if (_Allocator != _Other._Allocator)
                {
                    _Rt_hash_table _Moved(static_cast<_Rt_hash_table &&>(_Other), _Allocator);
                    _Hasher = _Other._Hasher;
                    _Equal = _Other._Equal;
                    _Tidy();
                    _Steal(_Moved);
                    return;
                }
            }
            _Hasher = static_cast<hasher &&>(_Other._Hasher);
            _Equal = static_cast<key_equal &&>(_Other._Equal);
            _Tidy();
            _Rt_propagate_on_move(_Allocator, _Other._Allocator);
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
            _Rt_hash_table &_Other) noexcept(_Alloc_traits::is_always_equal::value && is_nothrow_swappable_v<hasher> &&
                                            is_nothrow_swappable_v<key_equal>)
        {
            if (this == std::addressof(_Other))
                return;

            using std::swap;
            swap(_Hasher, _Other._Hasher);
            swap(_Equal, _Other._Equal);
            _Rt_propagate_on_swap(_Allocator, _Other._Allocator);

            _Rt_hash_link _Temp_end;
            _Move_list(_Temp_end, _End);
            _Move_list(_End, _Other._End);
            _Move_list(_Other._End, _Temp_end);
            swap(_Buckets, _Other._Buckets);
            swap(_Bucket_count, _Other._Bucket_count);
            swap(_Shift, _Other._Shift);
            swap(_Size, _Other._Size);
            swap(_Max_load, _Other._Max_load);
        }

    public:
        /* Iterators */

        _RTCPP_NODISCARD iterator begin() noexcept { return iterator(_End._Next); }
        _RTCPP_NODISCARD const_iterator begin() const noexcept { return const_iterator(_End._Next); }
        _RTCPP_NODISCARD iterator end() noexcept { return iterator(&_End); }
        _RTCPP_NODISCARD const_iterator end() const noexcept { return const_iterator(&_End); }
        _RTCPP_NODISCARD const_iterator cbegin() const noexcept { return begin(); }
        _RTCPP_NODISCARD const_iterator cend() const noexcept { return end(); }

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

        /* Removal */

        iterator
        erase(
            iterator _Where)
        {
            return _Erase_at(_Where._Rt_link());
        }

        iterator
        erase(
            const_iterator _Where)
        {
            return _Erase_at(_Where._Rt_link());
        }

        size_type
        erase(
            const key_type &_Key)
        {
            /* Find the whole run first: _Key may live in one of the nodes going away */
            const pair<_Rt_hash_link *, _Rt_hash_link *> _Range = _Equal_range(_Key);
            size_type _Removed = 0;
            for (_Rt_hash_link *_Link = _Range.first; _Link != _Range.second; ++_Removed)
                _Link = _Erase_at(_Link)._Rt_link();
            return _Removed;
        }

        iterator
        erase(
            const_iterator _First,
            const_iterator _Last)
        {
            _Rt_hash_link *_Link = _First._Rt_link();
            while (_Link != _Last._Rt_link())
                _Link = _Erase_at(_Link)._Rt_link();
            return iterator(_Link);
        }

        void
        clear() noexcept
        {
            _Destroy_nodes();
            for (size_type _Index = 0; _Index < _Bucket_count; ++_Index)
                _Buckets[_Index] = nullptr;
        }

        /* Observers */

        _RTCPP_NODISCARD hasher hash_function() const { return _Hasher; }
        _RTCPP_NODISCARD key_equal key_eq() const { return _Equal; }

        /* Lookup */

        _RTCPP_NODISCARD iterator
        find(
            const key_type &_Key)
        {
            return iterator(_Find(_Key, _Hash_of(_Key)));
        }

        _RTCPP_NODISCARD const_iterator
        find(
            const key_type &_Key) const
        {
            return const_iterator(_Find(_Key, _Hash_of(_Key)));
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD iterator
        find(
            const _Other &_Key)
        {
            return iterator(_Find(_Key, _Hash_of(_Key)));
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD const_iterator
        find(
            const _Other &_Key) const
        {
            return const_iterator(_Find(_Key, _Hash_of(_Key)));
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
            return _Find(_Key, _Hash_of(_Key)) != &_End;
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD bool
        contains(
            const _Other &_Key) const
        {
            return _Find(_Key, _Hash_of(_Key)) != &_End;
        }

        _RTCPP_NODISCARD pair<iterator, iterator>
        equal_range(
            const key_type &_Key)
        {
            const auto _Range = _Equal_range(_Key);
            return { iterator(_Range.first), iterator(_Range.second) };
        }

        _RTCPP_NODISCARD pair<const_iterator, const_iterator>
        equal_range(
            const key_type &_Key) const
        {
            const auto _Range = _Equal_range(_Key);
            return { const_iterator(_Range.first), const_iterator(_Range.second) };
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD pair<iterator, iterator>
        equal_range(
            const _Other &_Key)
        {
            const auto _Range = _Equal_range(_Key);
            return { iterator(_Range.first), iterator(_Range.second) };
        }

        template <class _Other>
            requires _Transparent<_Other>
        _RTCPP_NODISCARD pair<const_iterator, const_iterator>
        equal_range(
            const _Other &_Key) const
        {
            const auto _Range = _Equal_range(_Key);
            return { const_iterator(_Range.first), const_iterator(_Range.second) };
        }

        /* Bucket interface */

        _RTCPP_NODISCARD size_type bucket_count() const noexcept { return _Bucket_count; }

        _RTCPP_NODISCARD size_type
        max_bucket_count() const noexcept
        {
            const _Bucket_alloc _Slots(_Allocator);
            const size_type _Limit = _Bucket_traits::max_size(_Slots);
            size_type _Power = 1;
            while (_Power <= _Limit / 2)
                _Power *= 2;
            return _Power;
        }

        _RTCPP_NODISCARD size_type
        bucket_size(
            size_type _Index) const
        {
            size_type _Total = 0;
            for (const_local_iterator _Where = begin(_Index); _Where != end(_Index); ++_Where)
                ++_Total;
            return _Total;
        }

        _RTCPP_NODISCARD size_type
        bucket(
            const key_type &_Key) const
        {
            return std::_Rt_hash_bucket_of(_Hash_of(_Key), _Shift);
        }

        _RTCPP_NODISCARD local_iterator
        begin(
            size_type _Index)
        {
            return local_iterator(_Buckets[_Index], &_End, _Index, _Shift);
        }

        _RTCPP_NODISCARD const_local_iterator
        begin(
            size_type _Index) const
        {
            return const_local_iterator(_Buckets[_Index], &_End, _Index, _Shift);
        }

        _RTCPP_NODISCARD local_iterator
        end(
            size_type _Index)
        {
            return local_iterator(nullptr, &_End, _Index, _Shift);
        }

        _RTCPP_NODISCARD const_local_iterator
        end(
            size_type _Index) const
        {
            return const_local_iterator(nullptr, &_End, _Index, _Shift);
        }

        _RTCPP_NODISCARD const_local_iterator
        cbegin(
            size_type _Index) const
        {
            return begin(_Index);
        }

        _RTCPP_NODISCARD const_local_iterator
        cend(
            size_type _Index) const
        {
            return end(_Index);
        }

        /* Hash policy */

        _RTCPP_NODISCARD float
        load_factor() const noexcept
        {
            return _Bucket_count ? static_cast<float>(_Size) / static_cast<float>(_Bucket_count) : 0.0f;
        }

        _RTCPP_NODISCARD float max_load_factor() const noexcept { return _Max_load; }

        void
        max_load_factor(
            float _Load)
        {
            _Max_load = _Load;
        }

        void
        rehash(
            size_type _Buckets_wanted)
        {
            size_type _Needed = _Min_buckets(_Size);
            if (_Needed < _Buckets_wanted)
                _Needed = _Buckets_wanted;
            const size_type _Count = _Round_buckets(_Needed ? _Needed : 1);
            if (_Count != _Bucket_count)
                _Rehash_to(_Count);
        }

        void
        reserve(
            size_type _Count)
        {
            rehash(_Min_buckets(_Count));
        }

        /* Container equality for the non-member operator== */
        _RTCPP_NODISCARD bool
        _Rt_equals(
            const _Rt_hash_table &_Other) const
        {
            if constexpr (_Traits::_Multi)
                return _Equal_multi(_Other);
            else
                return _Equal_unique(_Other);
        }

        /* Checks the bucket layout; for tests */
        _RTCPP_NODISCARD bool
        _Rt_check_invariants() const
        {
            size_type _Seen = 0;
            const _Rt_hash_link *_Prev = &_End;
            for (const _Rt_hash_link *_Link = _End._Next; _Link != &_End; _Link = _Link->_Next)
            {
                if (_Link->_Prev != _Prev || !_Bucket_count)
                    return false;
                const _Node *_Item_node = static_cast<const _Node *>(_Link);
                if (_Item_node->_Hash != _Hash_of(_Traits::_Key_of(_Item_node->_Item)))
                    return false;
                const size_t _Index = std::_Rt_hash_bucket_of(_Item_node->_Hash, _Shift);
                const bool _Starts_bucket =
                    _Prev == &_End || std::_Rt_hash_bucket_of(static_cast<const _Node *>(_Prev)->_Hash, _Shift) != _Index;
                if (_Starts_bucket != (_Buckets[_Index] == _Link))
                    return false;
                _Prev = _Link;
                ++_Seen;
            }
            if (_End._Prev != _Prev || _Seen != _Size)
                return false;

            /* Every non-empty bucket is reached exactly once above, so count them against the slots */
            size_type _Slots_used = 0;
            for (size_type _Index = 0; _Index < _Bucket_count; ++_Index)
                _Slots_used += _Buckets[_Index] ? 1 : 0;
            size_type _Runs = 0;
            _Prev = &_End;
            for (const _Rt_hash_link *_Link = _End._Next; _Link != &_End; _Link = _Link->_Next)
            {
                if (_Prev == &_End || std::_Rt_hash_bucket_of(static_cast<const _Node *>(_Prev)->_Hash, _Shift) !=
                                          std::_Rt_hash_bucket_of(static_cast<const _Node *>(_Link)->_Hash, _Shift))
                    ++_Runs;
                _Prev = _Link;
            }
            return _Runs == _Slots_used;
        }

    protected:
        static const key_type &
        _Key_at(
            const _Rt_hash_link *_Link) noexcept
        {
            return _Traits::_Key_of(static_cast<const _Node *>(_Link)->_Item);
        }

        template <class _Other>
        size_t
        _Hash_of(
            const _Other &_Key) const
        {
            return static_cast<size_t>(_Hasher(_Key));
        }

        size_t
        _Bucket_index(
            size_t _Hash) const noexcept
        {
            return std::_Rt_hash_bucket_of(_Hash, _Shift);
        }

        void
        _Reset() noexcept
        {
            _End._Next = &_End;
            _End._Prev = &_End;
            _Buckets = nullptr;
            _Bucket_count = 0;
            _Shift = _Rt_hash_size_bits;
            _Size = 0;
            _Max_load = 1.0f;
        }

        /* Moves the node chain hanging off _From onto _To, leaving _From empty */
        static void
        _Move_list(
            _Rt_hash_link &_To,
            _Rt_hash_link &_From) noexcept
        {
            if (_From._Next == &_From)
            {
                _To._Next = &_To;
                _To._Prev = &_To;
                return;
            }
            _To._Next = _From._Next;
            _To._Prev = _From._Prev;
            _To._Next->_Prev = &_To;
            _To._Prev->_Next = &_To;
            _From._Next = &_From;
            _From._Prev = &_From;
        }

        void
        _Steal(
            _Rt_hash_table &_Other) noexcept
        {
            _Move_list(_End, _Other._End);
            _Buckets = _Other._Buckets;
            _Bucket_count = _Other._Bucket_count;
            _Shift = _Other._Shift;
            _Size = _Other._Size;
            _Max_load = _Other._Max_load;

            const float _Load = _Other._Max_load;
            _Other._Reset();
            _Other._Max_load = _Load;
        }

        void
        _Destroy_nodes() noexcept
        {
            _Rt_hash_link *_Link = _End._Next;
            while (_Link != &_End)
            {
                _Rt_hash_link *_Next = _Link->_Next;
                std::_Rt_node_destroy(_Allocator, static_cast<_Node *>(_Link));
                _Link = _Next;
            }
            _End._Next = &_End;
            _End._Prev = &_End;
            _Size = 0;
        }

        void
        _Free_buckets() noexcept
        {
            if (_Buckets)
            {
                _Bucket_alloc _Slots(_Allocator);
                using _Slot_pointer = typename _Bucket_traits::pointer;
                _Bucket_traits::deallocate(_Slots, pointer_traits<_Slot_pointer>::pointer_to(*_Buckets), _Bucket_count);
            }
            _Buckets = nullptr;
            _Bucket_count = 0;
            _Shift = _Rt_hash_size_bits;
        }

        void
        _Tidy() noexcept
        {
            _Destroy_nodes();
            _Free_buckets();
        }

        /* Buckets needed for _Count elements under the current maximum load factor */
        size_type
        _Min_buckets(
            size_type _Count) const
        {
            const float _Wanted = static_cast<float>(_Count) / _Max_load;
            if (!(_Wanted < static_cast<float>(max_bucket_count())))
                _Rt_throw_length_error("unordered container too many buckets");
            size_type _Result = static_cast<size_type>(_Wanted);
            if (static_cast<float>(_Result) < _Wanted)
                ++_Result;
            return _Result;
        }

        size_type
        _Round_buckets(
            size_type _Count) const
        {
            const size_type _Limit = max_bucket_count();
            if (_Count > _Limit)
                _Rt_throw_length_error("unordered container too many buckets");
            size_type _Power = 1;
            while (_Power < _Count)
                _Power *= 2;
            return _Power;
        }

        /* Puts a node at the front of its bucket, which keeps the bucket contiguous */
        void
        _Link_front(
            _Rt_hash_link *_Link) noexcept
        {
            const size_t _Index = _Bucket_index(static_cast<_Node *>(_Link)->_Hash);
            _Rt_hash_link *_Before = _Buckets[_Index] ? _Buckets[_Index] : _End._Next;
            _Link_before(_Before, _Link);
            _Buckets[_Index] = _Link;
        }

        static void
        _Link_before(
            _Rt_hash_link *_Where,
            _Rt_hash_link *_Link) noexcept
        {
            _Link->_Next = _Where;
            _Link->_Prev = _Where->_Prev;
            _Where->_Prev->_Next = _Link;
            _Where->_Prev = _Link;
        }

        /* Links a node next to an equal one, so equal keys stay adjacent */
        void
        _Link_beside(
            _Rt_hash_link *_Equal_link,
            _Rt_hash_link *_Link) noexcept
        {
            _Link_before(_Equal_link, _Link);
            const size_t _Index = _Bucket_index(static_cast<_Node *>(_Link)->_Hash);
            if (_Buckets[_Index] == _Equal_link)
                _Buckets[_Index] = _Link;
        }

        void
        _Unlink(
            _Rt_hash_link *_Link) noexcept
        {
            const size_t _Index = _Bucket_index(static_cast<_Node *>(_Link)->_Hash);
            if (_Buckets[_Index] == _Link)
            {
                _Rt_hash_link *_Next = _Link->_Next;
                const bool _Same = _Next != &_End && _Bucket_index(static_cast<_Node *>(_Next)->_Hash) == _Index;
                _Buckets[_Index] = _Same ? _Next : nullptr;
            }
            _Link->_Prev->_Next = _Link->_Next;
            _Link->_Next->_Prev = _Link->_Prev;
            --_Size;
        }

        void
        _Rehash_to(
            size_type _Count)
        {
            _Bucket_alloc _Slots(_Allocator);
            _Rt_hash_link **_New_buckets = std::to_address(_Bucket_traits::allocate(_Slots, _Count));
            for (size_type _Index = 0; _Index < _Count; ++_Index)
                _New_buckets[_Index] = nullptr;

            _Rt_hash_link *_Last = _End._Prev;
            _End._Next = &_End;
            _End._Prev = &_End;

            const size_type _Kept_size = _Size;
            _Free_buckets();
            _Buckets = _New_buckets;
            _Bucket_count = _Count;
            unsigned _Bits = 0;
            while ((static_cast<size_type>(1) << _Bits) < _Count)
                ++_Bits;
            _Shift = _Rt_hash_size_bits - _Bits;

            /* Relinking from the back keeps each bucket in its old relative order */
            while (_Last != &_End)
            {
                _Rt_hash_link *_Prev = _Last->_Prev;
                _Link_front(_Last);
                _Last = _Prev;
            }
            _Size = _Kept_size;
        }

        /* Grows so one more element fits under the maximum load factor */
        void
        _Reserve_one()
        {
            if (_Size == max_size())
                _Rt_throw_length_error("unordered container too long");
            const size_type _Wanted = _Size + 1;
            if (_Bucket_count && static_cast<float>(_Wanted) <= static_cast<float>(_Bucket_count) * _Max_load)
                return;

            size_type _Count = _Min_buckets(_Wanted);
            if (_Count < _Bucket_count * 2)
                _Count = _Bucket_count * 2;
            _Rehash_to(_Round_buckets(_Count ? _Count : 1));
        }

        template <class _Other>
        _Rt_hash_link *
        _Find(
            const _Other &_Key,
            size_t _Hash) const
        {
            _Rt_hash_link *_End_link = const_cast<_Rt_hash_link *>(&_End);
            if (!_Bucket_count)
                return _End_link;

            const size_t _Index = _Bucket_index(_Hash);
            for (_Rt_hash_link *_Link = _Buckets[_Index]; _Link && _Link != _End_link; _Link = _Link->_Next)
            {
                const _Node *_Item_node = static_cast<const _Node *>(_Link);
                if (_Bucket_index(_Item_node->_Hash) != _Index)
                    break;
                if (_Item_node->_Hash == _Hash && _Equal(_Key, _Traits::_Key_of(_Item_node->_Item)))
                    return _Link;
            }
            return _End_link;
        }

        template <class _Other>
        pair<_Rt_hash_link *, _Rt_hash_link *>
        _Equal_range(
            const _Other &_Key) const
        {
            const size_t _Hash = _Hash_of(_Key);
            _Rt_hash_link *_First = _Find(_Key, _Hash);
            _Rt_hash_link *_Last = _First;
            if (_First == &_End)
                return { _First, _Last };

            _Last = _First->_Next;
            if constexpr (_Traits::_Multi || _Transparent<_Other>)
            {
                while (_Last != &_End && static_cast<const _Node *>(_Last)->_Hash == _Hash && _Equal(_Key, _Key_at(_Last)))
                    _Last = _Last->_Next;
            }
            return { _First, _Last };
        }

        template <class _Other>
        size_type
        _Count(
            const _Other &_Key) const
        {
            const auto _Range = _Equal_range(_Key);
            size_type _Total = 0;
            for (const _Rt_hash_link *_Link = _Range.first; _Link != _Range.second; _Link = _Link->_Next)
                ++_Total;
            return _Total;
        }

        iterator
        _Erase_at(
            _Rt_hash_link *_Link) noexcept
        {
            _Rt_hash_link *_Next = _Link->_Next;
            _Unlink(_Link);
            std::_Rt_node_destroy(_Allocator, static_cast<_Node *>(_Link));
            return iterator(_Next);
        }

        /* Copies (or moves) every node, keeping the source's order and bucket count */
        template <class _Move>
        void
        _Copy_from(
            const _Rt_hash_table &_Other,
            _Move)
        {
            if (!_Other._Size)
                return;

            _RTCPP_TRY
            {
                _Rehash_to(_Other._Bucket_count);
                for (_Rt_hash_link *_Link = _Other._End._Prev; _Link != &_Other._End; _Link = _Link->_Prev)
                {
                    _Node *_Source = static_cast<_Node *>(_Link);
                    _Node *_Copy;
                    if constexpr (_Move::value)
                        _Copy = std::_Rt_node_create<_Node>(_Allocator, static_cast<value_type &&>(_Source->_Item));
                    else
                        _Copy = std::_Rt_node_create<_Node>(_Allocator, static_cast<const value_type &>(_Source->_Item));
                    _Copy->_Hash = _Source->_Hash;
                    _Link_front(_Copy);
                    ++_Size;
                }
            }
            _RTCPP_CATCH_ALL
            {
                _Tidy();
                _RTCPP_RETHROW;
            }
        }

        template <class... _Args>
        _Node *
        _Make_node(
            _Args &&..._Arguments)
        {
            return std::_Rt_node_create<_Node>(_Allocator, static_cast<_Args &&>(_Arguments)...);
        }

        /* Links a built node that has its hash, growing first; frees it if growing throws */
        iterator
        _Insert_built_unique(
            _Node *_New)
        {
            _Rt_node_guard<_Node, allocator_type> _Guard{ _Allocator, _New };
            _Reserve_one();
            _Link_front(_Guard._Release());
            ++_Size;
            return iterator(_New);
        }

        iterator
        _Insert_built_multi(
            _Node *_New,
            _Rt_hash_link *_Hint)
        {
            _Rt_node_guard<_Node, allocator_type> _Guard{ _Allocator, _New };
            _Reserve_one();
            const key_type &_Key = _Traits::_Key_of(_New->_Item);
            _Rt_hash_link *_Same = _Hint;
            if (_Same == &_End || static_cast<_Node *>(_Same)->_Hash != _New->_Hash || !_Equal(_Key, _Key_at(_Same)))
                _Same = _Find(_Key, _New->_Hash);
            _Guard._Release();
            if (_Same != &_End)
                _Link_beside(_Same, _New);
            else
                _Link_front(_New);
            ++_Size;
            return iterator(_New);
        }

        template <class... _Args>
        pair<iterator, bool>
        _Emplace_unique(
            _Args &&..._Arguments)
        {
            /* An argument that already is a value names the key without building a node */
            if constexpr (sizeof...(_Args) == 1 && (is_same_v<remove_cvref_t<_Args>, value_type> && ...))
            {
                const size_t _Hash = _Hash_of(_Traits::_Key_of(_Arguments...));
                _Rt_hash_link *_Found = _Find(_Traits::_Key_of(_Arguments...), _Hash);
                if (_Found != &_End)
                    return { iterator(_Found), false };
                _Node *_New = _Make_node(static_cast<_Args &&>(_Arguments)...);
                _New->_Hash = _Hash;
                return { _Insert_built_unique(_New), true };
            }
            else
            {
                _Rt_node_guard<_Node, allocator_type> _Guard{ _Allocator, _Make_node(static_cast<_Args &&>(_Arguments)...) };
                const key_type &_Key = _Traits::_Key_of(_Guard._Raw->_Item);
                const size_t _Hash = _Hash_of(_Key);
                _Rt_hash_link *_Found = _Find(_Key, _Hash);
                if (_Found != &_End)
                    return { iterator(_Found), false };
                _Guard._Raw->_Hash = _Hash;
                return { _Insert_built_unique(_Guard._Release()), true };
            }
        }

        template <class... _Args>
        iterator
        _Emplace_multi(
            _Args &&..._Arguments)
        {
            _Node *_New = _Make_node(static_cast<_Args &&>(_Arguments)...);
            _RTCPP_TRY
            {
                _New->_Hash = _Hash_of(_Traits::_Key_of(_New->_Item));
            }
            _RTCPP_CATCH_ALL
            {
                std::_Rt_node_destroy(_Allocator, _New);
                _RTCPP_RETHROW;
            }
            return _Insert_built_multi(_New, &_End);
        }

        template <class... _Args>
        iterator
        _Emplace_multi_hint(
            const_iterator _Hint,
            _Args &&..._Arguments)
        {
            _Node *_New = _Make_node(static_cast<_Args &&>(_Arguments)...);
            _RTCPP_TRY
            {
                _New->_Hash = _Hash_of(_Traits::_Key_of(_New->_Item));
            }
            _RTCPP_CATCH_ALL
            {
                std::_Rt_node_destroy(_Allocator, _New);
                _RTCPP_RETHROW;
            }
            return _Insert_built_multi(_New, _Hint._Rt_link());
        }

        /* try_emplace: the key is looked up before anything is built */
        template <class _Key_arg, class... _Args>
        pair<iterator, bool>
        _Try_emplace(
            _Key_arg &&_Key,
            _Args &&..._Arguments)
        {
            const size_t _Hash = _Hash_of(_Key);
            _Rt_hash_link *_Found = _Find(_Key, _Hash);
            if (_Found != &_End)
                return { iterator(_Found), false };
            _Node *_New = _Make_node(piecewise_construct, std::forward_as_tuple(static_cast<_Key_arg &&>(_Key)),
                                     std::forward_as_tuple(static_cast<_Args &&>(_Arguments)...));
            _New->_Hash = _Hash;
            return { _Insert_built_unique(_New), true };
        }

        template <class _Key_arg, class _Mapped_arg>
        pair<iterator, bool>
        _Insert_or_assign(
            _Key_arg &&_Key,
            _Mapped_arg &&_Mapped)
        {
            const size_t _Hash = _Hash_of(_Key);
            _Rt_hash_link *_Found = _Find(_Key, _Hash);
            if (_Found != &_End)
            {
                static_cast<_Node *>(_Found)->_Item.second = static_cast<_Mapped_arg &&>(_Mapped);
                return { iterator(_Found), false };
            }
            _Node *_New = _Make_node(static_cast<_Key_arg &&>(_Key), static_cast<_Mapped_arg &&>(_Mapped));
            _New->_Hash = _Hash;
            return { _Insert_built_unique(_New), true };
        }

        /* Node handles */

        template <class _Handle>
        _Handle
        _Extract_at(
            _Rt_hash_link *_Link) noexcept
        {
            _Unlink(_Link);
            return _Handle(_Rt_node_handle_tag{}, static_cast<_Node *>(_Link), _Allocator);
        }

        template <class _Handle>
        _Handle
        _Extract_key(
            const key_type &_Key)
        {
            _Rt_hash_link *_Link = _Find(_Key, _Hash_of(_Key));
            if (_Link == &_End)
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
            const key_type &_Key = _Traits::_Key_of(_Raw->_Item);
            const size_t _Hash = _Hash_of(_Key);
            _Rt_hash_link *_Found = _Find(_Key, _Hash);
            if (_Found != &_End)
                return { iterator(_Found), false, static_cast<_Handle &&>(_Handle_value) };
            _Reserve_one();
            _Handle_value._Rt_release();
            _Raw->_Hash = _Hash;
            _Link_front(_Raw);
            ++_Size;
            return { iterator(_Raw), true, _Handle() };
        }

        template <class _Handle>
        iterator
        _Insert_node_multi(
            _Handle &&_Handle_value,
            _Rt_hash_link *_Hint)
        {
            if (_Handle_value.empty())
                return end();
            _Node *_Raw = _Handle_value._Rt_node();
            const key_type &_Key = _Traits::_Key_of(_Raw->_Item);
            const size_t _Hash = _Hash_of(_Key);
            _Reserve_one();
            _Handle_value._Rt_release();
            _Raw->_Hash = _Hash;
            _Rt_hash_link *_Same = _Hint;
            if (_Same == &_End || static_cast<_Node *>(_Same)->_Hash != _Hash || !_Equal(_Key, _Key_at(_Same)))
                _Same = _Find(_Key, _Hash);
            if (_Same != &_End)
                _Link_beside(_Same, _Raw);
            else
                _Link_front(_Raw);
            ++_Size;
            return iterator(_Raw);
        }

        /* Moves nodes over from a table with the same node type; hashes are recomputed with this hasher */
        template <class _Other_traits>
        void
        _Merge(
            _Rt_hash_table<_Other_traits> &_Source)
        {
            if (static_cast<void *>(this) == static_cast<void *>(std::addressof(_Source)))
                return;

            _Rt_hash_link *_Link = _Source._End._Next;
            while (_Link != &_Source._End)
            {
                _Rt_hash_link *_Next = _Link->_Next;
                _Node *_Raw = static_cast<_Node *>(_Link);
                const key_type &_Key = _Traits::_Key_of(_Raw->_Item);
                const size_t _Hash = _Hash_of(_Key);
                _Rt_hash_link *_Same = _Find(_Key, _Hash);
                if (!_Traits::_Multi && _Same != &_End)
                {
                    _Link = _Next;
                    continue;
                }
                _Reserve_one();
                _Source._Unlink(_Link);
                _Raw->_Hash = _Hash;
                if (_Same != &_End)
                    _Link_beside(_Same, _Raw);
                else
                    _Link_front(_Raw);
                ++_Size;
                _Link = _Next;
            }
        }

        /* Equality for unique keys: every element has an equal element under the same key */
        bool
        _Equal_unique(
            const _Rt_hash_table &_Other) const
        {
            if (_Size != _Other._Size)
                return false;
            for (const _Rt_hash_link *_Link = _End._Next; _Link != &_End; _Link = _Link->_Next)
            {
                const _Node *_Item_node = static_cast<const _Node *>(_Link);
                const _Rt_hash_link *_Found = _Other._Find(_Traits::_Key_of(_Item_node->_Item), _Other._Hash_of(_Traits::_Key_of(_Item_node->_Item)));
                if (_Found == &_Other._End || !(static_cast<const _Node *>(_Found)->_Item == _Item_node->_Item))
                    return false;
            }
            return true;
        }

        /* Equality for equal keys: each run of equal keys is a permutation of the other's run */
        bool
        _Equal_multi(
            const _Rt_hash_table &_Other) const
        {
            if (_Size != _Other._Size)
                return false;

            const _Rt_hash_link *_Run = _End._Next;
            while (_Run != &_End)
            {
                const key_type &_Key = _Key_at(_Run);
                const auto _Mine_end = _Run_end(_Run);
                const auto _Theirs = _Other._Equal_range(_Key);

                size_type _Mine_count = 0;
                for (const _Rt_hash_link *_Link = _Run; _Link != _Mine_end; _Link = _Link->_Next)
                    ++_Mine_count;
                size_type _Their_count = 0;
                for (const _Rt_hash_link *_Link = _Theirs.first; _Link != _Theirs.second; _Link = _Link->_Next)
                    ++_Their_count;
                if (_Mine_count != _Their_count)
                    return false;

                for (const _Rt_hash_link *_Link = _Run; _Link != _Mine_end; _Link = _Link->_Next)
                {
                    const value_type &_Value = static_cast<const _Node *>(_Link)->_Item;

                    /* Count each distinct value once, at its first appearance in the run */
                    bool _Seen_before = false;
                    for (const _Rt_hash_link *_Earlier = _Run; _Earlier != _Link; _Earlier = _Earlier->_Next)
                    {
                        if (static_cast<const _Node *>(_Earlier)->_Item == _Value)
                        {
                            _Seen_before = true;
                            break;
                        }
                    }
                    if (_Seen_before)
                        continue;

                    size_type _Here = 0;
                    for (const _Rt_hash_link *_Scan = _Link; _Scan != _Mine_end; _Scan = _Scan->_Next)
                        _Here += static_cast<const _Node *>(_Scan)->_Item == _Value ? 1 : 0;
                    size_type _There = 0;
                    for (const _Rt_hash_link *_Scan = _Theirs.first; _Scan != _Theirs.second; _Scan = _Scan->_Next)
                        _There += static_cast<const _Node *>(_Scan)->_Item == _Value ? 1 : 0;
                    if (_Here != _There)
                        return false;
                }
                _Run = _Mine_end;
            }
            return true;
        }

        const _Rt_hash_link *
        _Run_end(
            const _Rt_hash_link *_Run) const
        {
            const _Node *_First = static_cast<const _Node *>(_Run);
            const _Rt_hash_link *_Link = _Run->_Next;
            while (_Link != &_End && static_cast<const _Node *>(_Link)->_Hash == _First->_Hash &&
                   _Equal(_Traits::_Key_of(_First->_Item), _Key_at(_Link)))
                _Link = _Link->_Next;
            return _Link;
        }

        _Rt_hash_link _End;
        _Rt_hash_link **_Buckets;
        size_type _Bucket_count;
        unsigned _Shift;
        size_type _Size;
        float _Max_load;
        _RTCPP_NO_UNIQUE_ADDRESS hasher _Hasher;
        _RTCPP_NO_UNIQUE_ADDRESS key_equal _Equal;
        _RTCPP_NO_UNIQUE_ADDRESS allocator_type _Allocator;
    };
}

/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <list> and <forward_list>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <list>
#include <forward_list>
#include <string>
#include <utility>
#include "rtcpptest.h"
#include "containertest.h"

using namespace std;

namespace
{
static_assert(bidirectional_iterator<list<int>::iterator> && bidirectional_iterator<list<int>::const_iterator>);
static_assert(forward_iterator<forward_list<int>::iterator> && forward_iterator<forward_list<int>::const_iterator>);
static_assert(is_nothrow_move_constructible_v<list<int>> && is_nothrow_move_assignable_v<list<int>>);
static_assert(is_nothrow_move_constructible_v<forward_list<int>> && is_nothrow_move_assignable_v<forward_list<int>>);
static_assert(is_same_v<decltype(list<int>().remove(0)), list<int>::size_type>);
static_assert(is_same_v<decltype(forward_list<int>().unique()), forward_list<int>::size_type>);
static_assert(is_convertible_v<list<int>::iterator, list<int>::const_iterator>);
static_assert(!is_convertible_v<list<int>::const_iterator, list<int>::iterator>);

template <class Container>
bool
RtcppSame(
    const Container &Values,
    std::initializer_list<int> Expected)
{
    auto Where = Values.begin();
    for (int Value : Expected)
    {
        if (Where == Values.end() || *Where != Value)
            return false;
        ++Where;
    }
    return Where == Values.end();
}

/* Element with a sort key and an arrival order, for stability checks */
struct RtcppKeyed
{
    int Key;
    int Order;
};

struct RtcppKeyLess
{
    bool
    operator()(
        const RtcppKeyed &Left,
        const RtcppKeyed &Right) const
    {
        return Left.Key < Right.Key;
    }
};

/* Plain array the randomized tests compare against */
struct RtcppArrayModel
{
    int Data[512];
    int Count = 0;

    void
    InsertAt(
        int Index,
        int Value)
    {
        for (int Move = Count; Move > Index; --Move)
            Data[Move] = Data[Move - 1];
        Data[Index] = Value;
        ++Count;
    }

    void
    EraseAt(
        int Index)
    {
        for (int Move = Index; Move + 1 < Count; ++Move)
            Data[Move] = Data[Move + 1];
        --Count;
    }
};

template <class Container>
bool
RtcppMatches(
    const Container &Values,
    const RtcppArrayModel &Model)
{
    int Index = 0;
    for (const int &Value : Values)
    {
        if (Index >= Model.Count || Model.Data[Index] != Value)
            return false;
        ++Index;
    }
    return Index == Model.Count;
}
}

RTCPP_TEST(ListBasics)
{
    list<int> Empty;
    RTCPP_CHECK(Empty.empty() && Empty.size() == 0 && Empty.begin() == Empty.end());

    list<int> Values{1, 2, 3};
    Values.push_front(0);
    Values.push_back(4);
    RTCPP_CHECK(RtcppSame(Values, {0, 1, 2, 3, 4}) && Values.size() == 5 && Values.front() == 0 && Values.back() == 4);

    int &Front = Values.emplace_front(-1);
    int &Back = Values.emplace_back(5);
    RTCPP_CHECK(Front == -1 && Back == 5 && Values.size() == 7);
    Values.pop_front();
    Values.pop_back();

    auto Where = Values.insert(next(Values.begin(), 2), 9);
    RTCPP_CHECK(*Where == 9 && RtcppSame(Values, {0, 1, 9, 2, 3, 4}));
    Where = Values.insert(Values.end(), 2, 7);
    RTCPP_CHECK(*Where == 7 && RtcppSame(Values, {0, 1, 9, 2, 3, 4, 7, 7}));
    Where = Values.insert(Values.begin(), 0, 5);
    RTCPP_CHECK(Where == Values.begin());
    Where = Values.insert(Values.begin(), {-3, -2});
    RTCPP_CHECK(*Where == -3 && Values.size() == 10);
    Where = Values.erase(Values.begin());
    RTCPP_CHECK(*Where == -2);
    Where = Values.erase(Values.begin(), next(Values.begin(), 2));
    RTCPP_CHECK(*Where == 1 && RtcppSame(Values, {1, 9, 2, 3, 4, 7, 7}));
    Where = Values.emplace(Values.end(), 8);
    RTCPP_CHECK(*Where == 8 && Values.back() == 8);

    int Sum = 0;
    for (auto Reverse = Values.rbegin(); Reverse != Values.rend(); ++Reverse)
        Sum = Sum * 2 + *Reverse;
    RTCPP_CHECK(Sum != 0 && *Values.crbegin() == 8 && *prev(Values.cend()) == 8);

    list<int> Sized(3);
    list<int> Filled(3, 4);
    RTCPP_CHECK(RtcppSame(Sized, {0, 0, 0}) && RtcppSame(Filled, {4, 4, 4}));
    Filled.resize(5, 1);
    RTCPP_CHECK(RtcppSame(Filled, {4, 4, 4, 1, 1}));
    Filled.resize(2);
    RTCPP_CHECK(RtcppSame(Filled, {4, 4}));
    Filled.resize(4);
    RTCPP_CHECK(RtcppSame(Filled, {4, 4, 0, 0}));

    Filled.assign({5, 6});
    RTCPP_CHECK(RtcppSame(Filled, {5, 6}));
    Filled.assign(3, 2);
    RTCPP_CHECK(RtcppSame(Filled, {2, 2, 2}));
    Filled = {1};
    RTCPP_CHECK(RtcppSame(Filled, {1}));

    list<int> Copy = Values;
    list<int> Moved = std::move(Copy);
    RTCPP_CHECK(Moved == Values && Copy.empty());
    Copy = Moved;
    Moved = std::move(Copy);
    RTCPP_CHECK(Moved == Values && Copy.empty());
    Moved.swap(Copy);
    RTCPP_CHECK(Moved.empty() && Copy == Values);
    swap(Moved, Copy);
    RTCPP_CHECK(Moved == Values);
    Moved.clear();
    RTCPP_CHECK(Moved.empty() && Moved.begin() == Moved.end());
}

RTCPP_TEST(ListCompareAndGuides)
{
    list<int> Left{1, 2, 3};
    list<int> Right{1, 2, 4};
    list<int> Shorter{1, 2};
    RTCPP_CHECK(Left != Right && Left < Right && Shorter < Left && (Left <=> Left) == 0 && Right > Left && Left >= Shorter);

    int Raw[] = {3, 4};
    list Deduced(begin(Raw), end(Raw));
    static_assert(is_same_v<decltype(Deduced), list<int>>);
    list FromList{1.5, 2.5};
    static_assert(is_same_v<decltype(FromList), list<double>>);
    forward_list FDeduced(begin(Raw), end(Raw));
    static_assert(is_same_v<decltype(FDeduced), forward_list<int>>);

    list<int> Erasing{1, 2, 1, 3, 1};
    RTCPP_CHECK(erase(Erasing, 1) == 3 && RtcppSame(Erasing, {2, 3}));
    RTCPP_CHECK(erase_if(Erasing, [](int Value) { return Value > 2; }) == 1 && RtcppSame(Erasing, {2}));
}

RTCPP_TEST(ListOperations)
{
    list<int> Target{1, 2, 3};
    list<int> Source{10, 11, 12};

    Target.splice(next(Target.begin()), Source);
    RTCPP_CHECK(RtcppSame(Target, {1, 10, 11, 12, 2, 3}) && Source.empty() && Target.size() == 6);

    Source.splice(Source.end(), Target, Target.begin());
    RTCPP_CHECK(RtcppSame(Source, {1}) && Target.size() == 5);

    Source.splice(Source.begin(), Target, next(Target.begin()), prev(Target.end()));
    RTCPP_CHECK(RtcppSame(Source, {11, 12, 2, 1}) && RtcppSame(Target, {10, 3}) && Source.size() == 4 && Target.size() == 2);

    /* Splicing within one list moves elements without changing the size */
    Source.splice(Source.begin(), Source, prev(Source.end()));
    RTCPP_CHECK(RtcppSame(Source, {1, 11, 12, 2}) && Source.size() == 4);
    Source.splice(Source.end(), Source, Source.begin(), next(Source.begin(), 2));
    RTCPP_CHECK(RtcppSame(Source, {12, 2, 1, 11}) && Source.size() == 4);
    Source.splice(Source.begin(), Source, Source.begin());
    RTCPP_CHECK(RtcppSame(Source, {12, 2, 1, 11}));

    /* Iterators to spliced elements stay valid and now walk the new list */
    auto Kept = Source.begin();
    Target.splice(Target.end(), std::move(Source));
    RTCPP_CHECK(*Kept == 12 && next(Kept, 4) == Target.end());

    list<int> Removing{5, 1, 5, 2, 5};
    RTCPP_CHECK(Removing.remove(5) == 3 && RtcppSame(Removing, {1, 2}));
    /* The value passed may be an element of the list itself */
    list<int> Self{7, 1, 7};
    RTCPP_CHECK(Self.remove(Self.front()) == 2 && RtcppSame(Self, {1}));
    RTCPP_CHECK(Removing.remove_if([](int Value) { return Value == 2; }) == 1);

    list<int> Dupes{1, 1, 2, 2, 2, 1, 3, 3};
    RTCPP_CHECK(Dupes.unique() == 4 && RtcppSame(Dupes, {1, 2, 1, 3}));
    list<int> Near{1, 2, 4, 5, 9};
    RTCPP_CHECK(Near.unique([](int Left, int Right) { return Right - Left == 1; }) == 2 && RtcppSame(Near, {1, 4, 9}));

    list<int> MergeA{1, 3, 5, 7};
    list<int> MergeB{2, 3, 6};
    MergeA.merge(MergeB);
    RTCPP_CHECK(RtcppSame(MergeA, {1, 2, 3, 3, 5, 6, 7}) && MergeB.empty() && MergeA.size() == 7);
    list<int> Descending{9, 4, 1};
    list<int> More{8, 2};
    Descending.merge(std::move(More), greater<int>());
    RTCPP_CHECK(RtcppSame(Descending, {9, 8, 4, 2, 1}));
    Descending.merge(Descending);
    RTCPP_CHECK(Descending.size() == 5);

    /* Merge is stable: equal keys from *this come first */
    list<RtcppKeyed> StableA{{1, 0}, {2, 1}, {2, 2}};
    list<RtcppKeyed> StableB{{2, 3}, {3, 4}};
    StableA.merge(StableB, RtcppKeyLess());
    int Orders[] = {0, 1, 2, 3, 4};
    int Index = 0;
    bool Stable = true;
    for (const RtcppKeyed &Item : StableA)
        Stable = Stable && Item.Order == Orders[Index++];
    RTCPP_CHECK(Stable);

    list<int> Sorting{5, 3, 9, 1, 3, 7};
    Sorting.sort();
    RTCPP_CHECK(RtcppSame(Sorting, {1, 3, 3, 5, 7, 9}));
    Sorting.sort(greater<>());
    RTCPP_CHECK(RtcppSame(Sorting, {9, 7, 5, 3, 3, 1}));
    Sorting.reverse();
    RTCPP_CHECK(RtcppSame(Sorting, {1, 3, 3, 5, 7, 9}) && *prev(Sorting.end()) == 9 && *Sorting.rbegin() == 9);
}

RTCPP_TEST(ListSortRandom)
{
    RtcppRng Rng{7};
    for (int Round = 0; Round < 20; ++Round)
    {
        const int Count = static_cast<int>(Rng.Below(700));
        list<RtcppKeyed> Values;
        for (int Item = 0; Item < Count; ++Item)
            Values.push_back({static_cast<int>(Rng.Below(50)), Item});

        auto First = Values.begin();
        const RtcppKeyed *FirstAddress = Count ? &*First : nullptr;
        Values.sort(RtcppKeyLess());

        bool Ordered = Values.size() == static_cast<size_t>(Count);
        const RtcppKeyed *Previous = nullptr;
        for (const RtcppKeyed &Item : Values)
        {
            if (Previous)
                Ordered = Ordered && (Previous->Key < Item.Key || (Previous->Key == Item.Key && Previous->Order < Item.Order));
            Previous = &Item;
        }
        /* Backward links are rebuilt too */
        int Backward = 0;
        for (auto Reverse = Values.rbegin(); Reverse != Values.rend(); ++Reverse)
            ++Backward;
        RTCPP_CHECK(Ordered && Backward == Count && (!Count || &*First == FirstAddress));
    }
}

RTCPP_TEST(ListRandomDifferential)
{
    RtcppRng Rng{11};
    list<int> Values;
    RtcppArrayModel Model;
    bool Good = true;

    for (int Step = 0; Step < 4000 && Good; ++Step)
    {
        const unsigned Action = Rng.Below(6);
        if ((Action <= 1 && Model.Count < 500) || Model.Count == 0)
        {
            const int Index = static_cast<int>(Rng.Below(static_cast<unsigned>(Model.Count + 1)));
            const int Value = static_cast<int>(Rng.Below(1000));
            Values.insert(next(Values.begin(), Index), Value);
            Model.InsertAt(Index, Value);
        }
        else if (Action == 2)
        {
            const int Index = static_cast<int>(Rng.Below(static_cast<unsigned>(Model.Count)));
            Values.erase(next(Values.begin(), Index));
            Model.EraseAt(Index);
        }
        else if (Action == 3)
        {
            const int Value = static_cast<int>(Rng.Below(1000));
            int Removed = 0;
            for (int Index = 0; Index < Model.Count;)
            {
                if (Model.Data[Index] % 7 == Value % 7)
                {
                    Model.EraseAt(Index);
                    ++Removed;
                }
                else
                {
                    ++Index;
                }
            }
            Good = Values.remove_if([Value](int Item) { return Item % 7 == Value % 7; }) == static_cast<size_t>(Removed);
        }
        else if (Action == 4)
        {
            /* Move one element to another position by splicing */
            const int From = static_cast<int>(Rng.Below(static_cast<unsigned>(Model.Count)));
            const int To = static_cast<int>(Rng.Below(static_cast<unsigned>(Model.Count + 1)));
            Values.splice(next(Values.begin(), To), Values, next(Values.begin(), From));
            const int Moving = Model.Data[From];
            if (To != From && To != From + 1)
            {
                Model.EraseAt(From);
                Model.InsertAt(To > From ? To - 1 : To, Moving);
            }
        }
        else
        {
            Values.reverse();
            for (int Index = 0; Index < Model.Count / 2; ++Index)
            {
                const int Temp = Model.Data[Index];
                Model.Data[Index] = Model.Data[Model.Count - 1 - Index];
                Model.Data[Model.Count - 1 - Index] = Temp;
            }
        }
        Good = Good && Values.size() == static_cast<size_t>(Model.Count) && RtcppMatches(Values, Model);
    }
    RTCPP_CHECK(Good);
}

RTCPP_TEST(ListAllocators)
{
    RtcppAllocStats Stats;
    {
        using Alloc = RtcppAlloc<int>;
        list<int, Alloc> First({1, 2, 3}, Alloc(1, &Stats));
        RTCPP_CHECK(Stats.Live == 3 && First.get_allocator().Id == 1);

        /* Moving into a list with an unequal allocator moves element by element */
        list<int, Alloc> Second(std::move(First), Alloc(2, &Stats));
        RTCPP_CHECK(Second.get_allocator().Id == 2 && RtcppSame(Second, {1, 2, 3}));
        list<int, Alloc> Third(std::move(Second), Alloc(2, &Stats));
        RTCPP_CHECK(Second.empty() && RtcppSame(Third, {1, 2, 3}));

        /* Without propagation, assignment keeps the target's allocator */
        list<int, Alloc> Fourth(Alloc(4, &Stats));
        Fourth = Third;
        RTCPP_CHECK(Fourth.get_allocator().Id == 4 && Fourth == Third);
        Fourth = std::move(Third);
        RTCPP_CHECK(Fourth.get_allocator().Id == 4 && RtcppSame(Fourth, {1, 2, 3}));

        using Propagating = RtcppAlloc<int, true, true, true>;
        list<int, Propagating> Left({1}, Propagating(5, &Stats));
        list<int, Propagating> Right({2, 3}, Propagating(6, &Stats));
        Left = Right;
        RTCPP_CHECK(Left.get_allocator().Id == 6 && Left == Right);
        list<int, Propagating> Other({4}, Propagating(7, &Stats));
        Left = std::move(Other);
        RTCPP_CHECK(Left.get_allocator().Id == 7 && RtcppSame(Left, {4}) && Other.empty());
        Left.swap(Right);
        RTCPP_CHECK(Left.get_allocator().Id == 6 && Right.get_allocator().Id == 7 && RtcppSame(Right, {4}));

        forward_list<int, Alloc> Forward({1, 2}, Alloc(8, &Stats));
        forward_list<int, Alloc> ForwardMoved(std::move(Forward), Alloc(9, &Stats));
        RTCPP_CHECK(RtcppSame(ForwardMoved, {1, 2}) && ForwardMoved.get_allocator().Id == 9);
    }
    RTCPP_CHECK(Stats.Live == 0 && Stats.Allocations > 0);
}

RTCPP_TEST(ListExceptionSafety)
{
    RtcppThrower::Live = 0;
    {
        list<RtcppThrower> Values;
        Values.emplace_back(1);
        Values.emplace_back(2);
        RtcppThrower Source[] = {7, 8, 9};

        /* Range insert is all or nothing */
        RtcppThrower::CopiesLeft = 2;
        bool Threw = false;
        try
        {
            Values.insert(next(Values.begin()), begin(Source), end(Source));
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppThrower::CopiesLeft = -1;
        RTCPP_CHECK(Threw && Values.size() == 2 && Values.front().Value == 1 && Values.back().Value == 2);

        RtcppThrower::CopiesLeft = 0;
        Threw = false;
        try
        {
            Values.push_back(Source[0]);
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppThrower::CopiesLeft = -1;
        RTCPP_CHECK(Threw && Values.size() == 2);

        /* A copy constructor that throws partway leaks nothing */
        for (int Item = 0; Item < 20; ++Item)
            Values.emplace_back(Item);
        RtcppThrower::CopiesLeft = 10;
        Threw = false;
        try
        {
            list<RtcppThrower> Copy(Values);
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppThrower::CopiesLeft = -1;
        RTCPP_CHECK(Threw && Values.size() == 22);

        /* A comparison that throws during sort keeps every element */
        int Calls = 0;
        Threw = false;
        try
        {
            Values.sort([&Calls](const RtcppThrower &Left, const RtcppThrower &Right) {
                if (++Calls == 30)
                    throw 1;
                return Left.Value < Right.Value;
            });
        }
        catch (int)
        {
            Threw = true;
        }
        int Seen = 0;
        int Sum = 0;
        for (const RtcppThrower &Item : Values)
        {
            ++Seen;
            Sum += Item.Value;
        }
        int Backward = 0;
        for (auto Reverse = Values.rbegin(); Reverse != Values.rend(); ++Reverse)
            ++Backward;
        RTCPP_CHECK(Threw && Seen == 22 && Backward == 22 && Sum == 3 + 190);

        forward_list<RtcppThrower> Forward(Values.begin(), Values.end());
        Calls = 0;
        Threw = false;
        try
        {
            Forward.sort([&Calls](const RtcppThrower &Left, const RtcppThrower &Right) {
                if (++Calls == 25)
                    throw 1;
                return Left.Value < Right.Value;
            });
        }
        catch (int)
        {
            Threw = true;
        }
        Seen = 0;
        for (const RtcppThrower &Item : Forward)
        {
            (void)Item;
            ++Seen;
        }
        RTCPP_CHECK(Threw && Seen == 22);
    }
    RTCPP_CHECK(RtcppThrower::Live == 0);
}

RTCPP_TEST(ForwardListBasics)
{
    forward_list<int> Values{3, 4};
    Values.push_front(2);
    int &Front = Values.emplace_front(1);
    RTCPP_CHECK(Front == 1 && RtcppSame(Values, {1, 2, 3, 4}) && !Values.empty());

    auto Where = Values.insert_after(Values.begin(), 9);
    RTCPP_CHECK(*Where == 9 && RtcppSame(Values, {1, 9, 2, 3, 4}));
    Where = Values.insert_after(Values.before_begin(), 2, 0);
    RTCPP_CHECK(*Where == 0 && RtcppSame(Values, {0, 0, 1, 9, 2, 3, 4}));
    Where = Values.insert_after(Values.cbefore_begin(), 0, 5);
    RTCPP_CHECK(Where == Values.before_begin());
    Where = Values.insert_after(next(Values.begin(), 6), {5, 6});
    RTCPP_CHECK(*Where == 6 && RtcppSame(Values, {0, 0, 1, 9, 2, 3, 4, 5, 6}));
    Where = Values.emplace_after(Values.before_begin(), -1);
    RTCPP_CHECK(*Where == -1);
    Where = Values.erase_after(Values.before_begin());
    RTCPP_CHECK(*Where == 0);
    Where = Values.erase_after(Values.before_begin(), next(Values.begin(), 3));
    RTCPP_CHECK(*Where == 9 && RtcppSame(Values, {9, 2, 3, 4, 5, 6}));
    Values.pop_front();
    RTCPP_CHECK(Values.front() == 2);

    Values.resize(3);
    RTCPP_CHECK(RtcppSame(Values, {2, 3, 4}));
    Values.resize(5, 8);
    RTCPP_CHECK(RtcppSame(Values, {2, 3, 4, 8, 8}));
    Values.resize(6);
    RTCPP_CHECK(RtcppSame(Values, {2, 3, 4, 8, 8, 0}));
    Values.assign({1, 2});
    RTCPP_CHECK(RtcppSame(Values, {1, 2}));
    Values.assign(3, 7);
    RTCPP_CHECK(RtcppSame(Values, {7, 7, 7}));

    forward_list<int> Sized(2);
    forward_list<int> Filled(2, 5);
    RTCPP_CHECK(RtcppSame(Sized, {0, 0}) && RtcppSame(Filled, {5, 5}));

    forward_list<int> Copy = Values;
    forward_list<int> Moved = std::move(Copy);
    RTCPP_CHECK(Moved == Values && Copy.empty());
    Copy = Moved;
    RTCPP_CHECK(Copy == Moved);
    Copy = {1};
    Moved.swap(Copy);
    RTCPP_CHECK(RtcppSame(Moved, {1}) && Copy == Values);
    RTCPP_CHECK(Moved < Copy && (Copy <=> Copy) == 0 && Moved != Copy);
    Moved.clear();
    RTCPP_CHECK(Moved.empty());
}

RTCPP_TEST(ForwardListOperations)
{
    forward_list<int> Target{1, 2, 3};
    forward_list<int> Source{10, 11, 12};

    Target.splice_after(Target.begin(), Source);
    RTCPP_CHECK(RtcppSame(Target, {1, 10, 11, 12, 2, 3}) && Source.empty());

    Source.splice_after(Source.before_begin(), Target, Target.begin());
    RTCPP_CHECK(RtcppSame(Source, {10}) && RtcppSame(Target, {1, 11, 12, 2, 3}));

    /* The open range (first, last) moves */
    Source.splice_after(Source.begin(), Target, Target.begin(), next(Target.begin(), 3));
    RTCPP_CHECK(RtcppSame(Source, {10, 11, 12}) && RtcppSame(Target, {1, 2, 3}));
    Source.splice_after(Source.before_begin(), std::move(Target), Target.before_begin(), Target.end());
    RTCPP_CHECK(RtcppSame(Source, {1, 2, 3, 10, 11, 12}) && Target.empty());

    forward_list<int> Removing{5, 1, 5, 2, 5};
    RTCPP_CHECK(Removing.remove(5) == 3 && RtcppSame(Removing, {1, 2}));
    forward_list<int> Self{7, 1, 7};
    RTCPP_CHECK(Self.remove(Self.front()) == 2 && RtcppSame(Self, {1}));

    forward_list<int> Dupes{1, 1, 2, 2, 2, 1, 3, 3};
    RTCPP_CHECK(Dupes.unique() == 4 && RtcppSame(Dupes, {1, 2, 1, 3}));

    forward_list<int> MergeA{1, 3, 5, 7};
    forward_list<int> MergeB{0, 2, 3, 6, 8};
    MergeA.merge(MergeB);
    RTCPP_CHECK(RtcppSame(MergeA, {0, 1, 2, 3, 3, 5, 6, 7, 8}) && MergeB.empty());

    forward_list<RtcppKeyed> StableA{{1, 0}, {2, 1}};
    forward_list<RtcppKeyed> StableB{{1, 2}, {2, 3}};
    StableA.merge(std::move(StableB), RtcppKeyLess());
    int Expected[] = {0, 2, 1, 3};
    int Index = 0;
    bool Stable = true;
    for (const RtcppKeyed &Item : StableA)
        Stable = Stable && Item.Order == Expected[Index++];
    RTCPP_CHECK(Stable && Index == 4);

    RtcppRng Rng{3};
    forward_list<RtcppKeyed> Sorting;
    for (int Item = 0; Item < 500; ++Item)
        Sorting.push_front({static_cast<int>(Rng.Below(20)), 500 - Item});
    Sorting.sort(RtcppKeyLess());
    bool Ordered = true;
    const RtcppKeyed *Previous = nullptr;
    int Count = 0;
    for (const RtcppKeyed &Item : Sorting)
    {
        if (Previous)
            Ordered = Ordered && (Previous->Key < Item.Key || (Previous->Key == Item.Key && Previous->Order < Item.Order));
        Previous = &Item;
        ++Count;
    }
    RTCPP_CHECK(Ordered && Count == 500);

    forward_list<int> Reversing{1, 2, 3, 4};
    Reversing.reverse();
    RTCPP_CHECK(RtcppSame(Reversing, {4, 3, 2, 1}));
    RTCPP_CHECK(erase(Reversing, 3) == 1 && erase_if(Reversing, [](int Value) { return Value % 2 == 0; }) == 2 && RtcppSame(Reversing, {1}));
}

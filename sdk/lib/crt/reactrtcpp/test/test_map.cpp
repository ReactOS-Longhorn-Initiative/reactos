/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <map> and <set>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <stdexcept>
#include <utility>
#include "rtcpptest.h"
#include "containertest.h"

using namespace std;

namespace
{
static_assert(bidirectional_iterator<map<int, int>::iterator> && bidirectional_iterator<set<int>::const_iterator>);
static_assert(is_same_v<map<int, int>::reference, pair<const int, int> &>);
static_assert(is_same_v<set<int>::iterator::reference, const int &>);
static_assert(is_convertible_v<map<int, int>::iterator, map<int, int>::const_iterator>);
static_assert(!is_convertible_v<map<int, int>::const_iterator, map<int, int>::iterator>);
static_assert(is_nothrow_move_constructible_v<map<int, int>> && is_nothrow_move_assignable_v<set<int>>);
static_assert(is_same_v<decltype(map<int, int>().insert(map<int, int>::node_type()).node), map<int, int>::node_type>);
static_assert(is_same_v<decltype(multiset<int>().insert(multiset<int>::node_type())), multiset<int>::iterator>);

/* Sorted array model with room for duplicates */
struct RtcppSortedModel
{
    int Keys[2048];
    int Values[2048];
    int Count = 0;

    int
    Lower(
        int Key) const
    {
        int Index = 0;
        while (Index < Count && Keys[Index] < Key)
            ++Index;
        return Index;
    }

    int
    Upper(
        int Key) const
    {
        int Index = Lower(Key);
        while (Index < Count && Keys[Index] == Key)
            ++Index;
        return Index;
    }

    void
    InsertAt(
        int Index,
        int Key,
        int Value)
    {
        for (int Move = Count; Move > Index; --Move)
        {
            Keys[Move] = Keys[Move - 1];
            Values[Move] = Values[Move - 1];
        }
        Keys[Index] = Key;
        Values[Index] = Value;
        ++Count;
    }

    void
    EraseRange(
        int First,
        int Last)
    {
        const int Gone = Last - First;
        for (int Move = First; Move + Gone < Count; ++Move)
        {
            Keys[Move] = Keys[Move + Gone];
            Values[Move] = Values[Move + Gone];
        }
        Count -= Gone;
    }
};

template <class Map>
bool
RtcppMapMatches(
    const Map &Values,
    const RtcppSortedModel &Model)
{
    if (Values.size() != static_cast<size_t>(Model.Count))
        return false;
    int Index = 0;
    for (const auto &Item : Values)
    {
        if (Item.first != Model.Keys[Index] || Item.second != Model.Values[Index])
            return false;
        ++Index;
    }
    return true;
}

/* Comparator with state, so merge between different comparator types is exercised */
struct RtcppReverseLess
{
    bool
    operator()(
        int Left,
        int Right) const
    {
        return Left > Right;
    }
};

struct RtcppMoveOnly
{
    int Value;

    explicit RtcppMoveOnly(
        int NewValue) : Value(NewValue)
    {
    }

    RtcppMoveOnly(RtcppMoveOnly &&) = default;
    RtcppMoveOnly &operator=(RtcppMoveOnly &&) = default;
};
}

RTCPP_TEST(MapBasics)
{
    map<int, string> Names;
    RTCPP_CHECK(Names.empty() && Names.begin() == Names.end() && Names._Rt_check_invariants());

    Names[3] = "three";
    Names[1] = "one";
    auto [Where, Inserted] = Names.insert({2, "two"});
    RTCPP_CHECK(Inserted && Where->second == "two" && Names.size() == 3);
    auto Again = Names.insert(pair<int, string>(2, "deux"));
    RTCPP_CHECK(!Again.second && Again.first->second == "two");
    auto Emplaced = Names.emplace(4, "four");
    RTCPP_CHECK(Emplaced.second && Emplaced.first->first == 4);
    RTCPP_CHECK(Names.emplace(4, "quatre").second == false && Names[4] == "four");

    int Expected = 1;
    bool Ordered = true;
    for (const auto &[Key, Value] : Names)
        Ordered = Ordered && Key == Expected++ && !Value.empty();
    RTCPP_CHECK(Ordered && Names.rbegin()->first == 4 && prev(Names.end())->first == 4);

    RTCPP_CHECK(Names.at(1) == "one");
    bool Threw = false;
    try
    {
        (void)Names.at(9);
    }
    catch (const out_of_range &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);
    const auto &Constant = Names;
    RTCPP_CHECK(Constant.at(3) == "three" && Constant.find(5) == Constant.end());

    /* try_emplace leaves its arguments alone when the key exists */
    string Spare = "spare";
    auto Tried = Names.try_emplace(1, std::move(Spare));
    RTCPP_CHECK(!Tried.second && Spare == "spare");
    Tried = Names.try_emplace(5, 3, 'x');
    RTCPP_CHECK(Tried.second && Tried.first->second == "xxx");
    auto Hinted = Names.try_emplace(Names.end(), 6, "six");
    RTCPP_CHECK(Hinted->first == 6 && Names.size() == 6);

    auto Assigned = Names.insert_or_assign(5, "five");
    RTCPP_CHECK(!Assigned.second && Names[5] == "five");
    Assigned = Names.insert_or_assign(7, "seven");
    RTCPP_CHECK(Assigned.second && Names.size() == 7);
    auto Hint = Names.insert_or_assign(Names.begin(), 0, "zero");
    RTCPP_CHECK(Hint == Names.begin() && Names._Rt_check_invariants());

    RTCPP_CHECK(Names.count(3) == 1 && Names.count(30) == 0 && Names.contains(7) && !Names.contains(8));
    RTCPP_CHECK(Names.lower_bound(4)->first == 4 && Names.upper_bound(4)->first == 5 && Names.lower_bound(8) == Names.end());
    auto Range = Names.equal_range(2);
    RTCPP_CHECK(Range.first->first == 2 && Range.second->first == 3);

    RTCPP_CHECK(Names.erase(0) == 1 && Names.erase(0) == 0);
    auto After = Names.erase(Names.find(3));
    RTCPP_CHECK(After->first == 4);
    After = Names.erase(Names.find(4), Names.find(6));
    RTCPP_CHECK(After->first == 6 && Names.size() == 4 && Names._Rt_check_invariants());

    map<int, string> Copy = Names;
    RTCPP_CHECK(Copy == Names && Copy._Rt_check_invariants());
    map<int, string> Moved = std::move(Copy);
    RTCPP_CHECK(Moved == Names && Copy.empty() && Copy._Rt_check_invariants() && Moved._Rt_check_invariants());
    Copy = {{9, "nine"}};
    Copy.swap(Moved);
    RTCPP_CHECK(Copy == Names && Moved.size() == 1 && Copy._Rt_check_invariants() && Moved._Rt_check_invariants());
    Moved = Copy;
    Copy = std::move(Moved);
    RTCPP_CHECK(Copy == Names);
    Copy.clear();
    RTCPP_CHECK(Copy.empty() && Copy._Rt_check_invariants());

    map<int, RtcppMoveOnly> Holder;
    Holder.emplace(piecewise_construct, forward_as_tuple(1), forward_as_tuple(5));
    Holder.try_emplace(2, 6);
    RTCPP_CHECK(Holder.at(2).Value == 6 && Holder.size() == 2);

    RTCPP_CHECK(Names.key_comp()(1, 2) && Names.value_comp()(*Names.begin(), *next(Names.begin())));
}

RTCPP_TEST(MapCompareAndGuides)
{
    map<int, int> Left{{1, 1}, {2, 2}};
    map<int, int> Right{{1, 1}, {2, 3}};
    RTCPP_CHECK(Left != Right && Left < Right && (Left <=> Left) == 0 && Right >= Left);

    set<int> Small{1, 2};
    set<int> Large{1, 3};
    RTCPP_CHECK(Small < Large && Small != Large && (Small <=> Small) == 0);
    multiset<int> Repeat{1, 1};
    const multiset<int> Same{1, 1};
    const multiset<int> Longer{1, 1, 2};
    RTCPP_CHECK(Repeat == Same && Repeat < Longer);

    pair<int, double> Raw[] = {{1, 1.0}, {2, 2.0}};
    map FromRange(begin(Raw), end(Raw));
    static_assert(is_same_v<decltype(FromRange), map<int, double>>);
    map FromList{pair{1, 'a'}, pair{2, 'b'}};
    static_assert(is_same_v<decltype(FromList), map<int, char>>);
    map WithCompare(begin(Raw), end(Raw), greater<int>());
    static_assert(is_same_v<decltype(WithCompare), map<int, double, greater<int>>>);
    multimap MultiFrom(begin(Raw), end(Raw));
    static_assert(is_same_v<decltype(MultiFrom), multimap<int, double>>);
    set SetFrom{3, 1, 2};
    static_assert(is_same_v<decltype(SetFrom), set<int>>);
    int Ints[] = {1, 2};
    multiset MultiSetFrom(begin(Ints), end(Ints), greater<>());
    static_assert(is_same_v<decltype(MultiSetFrom), multiset<int, greater<>>>);
    RTCPP_CHECK(WithCompare.begin()->first == 2 && *SetFrom.begin() == 1 && *MultiSetFrom.begin() == 2);

    map<int, int> Erasing{{1, 1}, {2, 2}, {3, 3}, {4, 4}};
    RTCPP_CHECK(erase_if(Erasing, [](const auto &Item) { return Item.first % 2 == 0; }) == 2 && Erasing.size() == 2);
    set<int> SetErasing{1, 2, 3, 4, 5};
    RTCPP_CHECK(erase_if(SetErasing, [](int Value) { return Value > 2; }) == 3 && SetErasing.size() == 2);
}

RTCPP_TEST(MapTransparent)
{
    map<string, int, less<>> Lookup{{"alpha", 1}, {"beta", 2}, {"gamma", 3}};
    RTCPP_CHECK(Lookup.find("beta")->second == 2 && Lookup.find(string_view("gamma"))->second == 3);
    RTCPP_CHECK(Lookup.count("alpha") == 1 && Lookup.contains("gamma") && !Lookup.contains("delta"));
    RTCPP_CHECK(Lookup.lower_bound("b")->first == "beta" && Lookup.upper_bound("beta")->first == "gamma");
    auto Range = Lookup.equal_range("alpha");
    RTCPP_CHECK(Range.first->second == 1 && Range.second->second == 2);

    set<string, less<>> Words{"x", "y"};
    RTCPP_CHECK(Words.contains("x") && Words.find("z") == Words.end());

    /* Without is_transparent the key type is converted instead */
    map<string, int> Plain{{"one", 1}};
    RTCPP_CHECK(Plain.find("one")->second == 1);
}

RTCPP_TEST(MapRandomStress)
{
    RtcppRng Rng{2026};
    map<int, int> Values;
    RtcppSortedModel Model;
    bool Good = true;

    for (int Step = 0; Step < 6000 && Good; ++Step)
    {
        const int Key = static_cast<int>(Rng.Below(600));
        const int Value = static_cast<int>(Rng.Below(100000));
        const int Index = Model.Lower(Key);
        const bool Present = Index < Model.Count && Model.Keys[Index] == Key;

        switch (Rng.Below(8))
        {
        case 0:
        case 1: {
            auto Result = Values.insert({Key, Value});
            Good = Result.second == !Present && Result.first->first == Key;
            if (!Present)
                Model.InsertAt(Index, Key, Value);
            break;
        }
        case 2: {
            /* Hints that are right, wrong, begin and end */
            auto Hint = Values.begin();
            const unsigned Choice = Rng.Below(4);
            if (Choice == 0)
                Hint = Values.lower_bound(Key);
            else if (Choice == 1)
                Hint = Values.end();
            else if (Choice == 2 && !Values.empty())
                advance(Hint, Rng.Below(static_cast<unsigned>(Values.size())));
            auto Result = Values.emplace_hint(Hint, Key, Value);
            Good = Result->first == Key;
            if (!Present)
                Model.InsertAt(Index, Key, Value);
            break;
        }
        case 3: {
            Good = Values.erase(Key) == (Present ? 1u : 0u);
            if (Present)
                Model.EraseRange(Index, Index + 1);
            break;
        }
        case 4: {
            if (Model.Count == 0)
                break;
            const int Victim = static_cast<int>(Rng.Below(static_cast<unsigned>(Model.Count)));
            Values.erase(next(Values.begin(), Victim));
            Model.EraseRange(Victim, Victim + 1);
            break;
        }
        case 5: {
            Values[Key] = Value;
            if (Present)
                Model.Values[Index] = Value;
            else
                Model.InsertAt(Index, Key, Value);
            break;
        }
        case 6: {
            /* Extract a node, change its key, put it back */
            if (Model.Count == 0)
                break;
            const int Victim = static_cast<int>(Rng.Below(static_cast<unsigned>(Model.Count)));
            auto Handle = Values.extract(next(Values.begin(), Victim));
            const int Moved = Model.Values[Victim];
            Model.EraseRange(Victim, Victim + 1);
            Handle.key() = Key;
            auto Result = Values.insert(std::move(Handle));
            const int Slot = Model.Lower(Key);
            const bool Taken = Slot < Model.Count && Model.Keys[Slot] == Key;
            Good = Result.inserted == !Taken && Result.node.empty() == !Taken && Result.position->first == Key;
            if (!Taken)
                Model.InsertAt(Slot, Key, Moved);
            break;
        }
        default: {
            const int Last = static_cast<int>(Rng.Below(600));
            if (Last < Key)
                break;
            Values.erase(Values.lower_bound(Key), Values.upper_bound(Last));
            Model.EraseRange(Model.Lower(Key), Model.Upper(Last));
            break;
        }
        }
        Good = Good && Values._Rt_check_invariants() && RtcppMapMatches(Values, Model);
    }
    RTCPP_CHECK(Good);

    /* Ascending and descending runs stress one-sided rebalancing */
    set<int> Sequential;
    for (int Value = 0; Value < 2000; ++Value)
        Sequential.insert(Sequential.end(), Value);
    for (int Value = 4000; Value >= 2000; --Value)
        Sequential.insert(Sequential.begin(), Value);
    RTCPP_CHECK(Sequential.size() == 4001 && Sequential._Rt_check_invariants());
    for (int Value = 0; Value < 4001; Value += 2)
        Sequential.erase(Value);
    RTCPP_CHECK(Sequential.size() == 2000 && Sequential._Rt_check_invariants() && *Sequential.begin() == 1);
    while (!Sequential.empty())
        Sequential.erase(Sequential.begin());
    RTCPP_CHECK(Sequential._Rt_check_invariants());
}

RTCPP_TEST(MultiRandomStress)
{
    RtcppRng Rng{99};
    multimap<int, int> Values;
    RtcppSortedModel Model;
    bool Good = true;
    int Serial = 0;

    for (int Step = 0; Step < 5000 && Good; ++Step)
    {
        const int Key = static_cast<int>(Rng.Below(80));
        const int Index = Model.Lower(Key);
        const int End = Model.Upper(Key);

        switch (Rng.Below(6))
        {
        case 0:
        case 1: {
            /* Plain insert goes to the end of the equal run */
            auto Result = Values.insert({Key, ++Serial});
            Good = Result->second == Serial;
            Model.InsertAt(End, Key, Serial);
            break;
        }
        case 2: {
            /* A valid hint inside the run inserts right before it */
            const int Offset = End > Index ? static_cast<int>(Rng.Below(static_cast<unsigned>(End - Index + 1))) : 0;
            auto Hint = next(Values.begin(), Index + Offset);
            auto Result = Values.emplace_hint(Hint, Key, ++Serial);
            Good = next(Result) == Hint;
            Model.InsertAt(Index + Offset, Key, Serial);
            break;
        }
        case 3: {
            /* A hint past the run lands at its end, one before it lands at its start */
            const bool Early = Rng.Below(2) == 0;
            auto Hint = Early ? Values.begin() : Values.end();
            const bool Valid = Early ? (Index == 0) : (End == Model.Count);
            auto Result = Values.insert(Hint, {Key, ++Serial});
            int Slot = Early ? Index : End;
            if (Valid)
                Slot = Early ? 0 : Model.Count;
            Good = Result->second == Serial;
            Model.InsertAt(Slot, Key, Serial);
            break;
        }
        case 4: {
            Good = Values.erase(Key) == static_cast<size_t>(End - Index);
            Model.EraseRange(Index, End);
            break;
        }
        default: {
            Good = Values.count(Key) == static_cast<size_t>(End - Index);
            auto Range = Values.equal_range(Key);
            Good = Good && distance(Values.begin(), Range.first) == Index && distance(Values.begin(), Range.second) == End;
            break;
        }
        }
        Good = Good && Values._Rt_check_invariants() && RtcppMapMatches(Values, Model);
    }
    RTCPP_CHECK(Good);

    multiset<int> Bag;
    for (int Round = 0; Round < 3000; ++Round)
        Bag.insert(static_cast<int>(Rng.Below(10)));
    size_t Total = 0;
    for (int Value = 0; Value < 10; ++Value)
        Total += Bag.count(Value);
    RTCPP_CHECK(Total == 3000 && Bag._Rt_check_invariants());
}

RTCPP_TEST(MapNodeHandles)
{
    map<int, string> Source{{1, "a"}, {2, "b"}, {3, "c"}};
    map<int, string>::node_type Empty;
    RTCPP_CHECK(Empty.empty() && !Empty);

    auto Handle = Source.extract(2);
    RTCPP_CHECK(!Handle.empty() && Handle.key() == 2 && Handle.mapped() == "b" && Source.size() == 2);
    RTCPP_CHECK(Source.extract(42).empty());

    const string *Address = &Handle.mapped();
    Handle.key() = 1;
    auto Result = Source.insert(std::move(Handle));
    RTCPP_CHECK(!Result.inserted && Result.position->first == 1 && !Result.node.empty() && Result.node.mapped() == "b");
    Result.node.key() = 7;
    auto Placed = Source.insert(Source.end(), std::move(Result.node));
    RTCPP_CHECK(Placed->first == 7 && &Placed->second == Address && Result.node.empty());

    /* Handle move and swap */
    auto First = Source.extract(Source.begin());
    map<int, string>::node_type Second;
    Second = std::move(First);
    RTCPP_CHECK(First.empty() && Second.key() == 1);
    swap(First, Second);
    RTCPP_CHECK(Second.empty() && First.key() == 1);
    First.swap(Second);
    RTCPP_CHECK(First.empty() && Second.mapped() == "a" && Second.get_allocator() == Source.get_allocator());

    /* Moving a node between map and multimap */
    multimap<int, string> Many;
    Many.insert(std::move(Second));
    Many.insert(Source.extract(3));
    RTCPP_CHECK(Many.size() == 2 && Source.size() == 1);

    set<int> Numbers{1, 2, 3};
    auto SetHandle = Numbers.extract(Numbers.begin());
    SetHandle.value() = 10;
    auto SetResult = Numbers.insert(std::move(SetHandle));
    RTCPP_CHECK(SetResult.inserted && *prev(Numbers.end()) == 10 && Numbers._Rt_check_invariants());

    /* merge across comparator types and between unique and multi containers */
    map<int, int> Unique{{1, 1}, {2, 2}, {5, 5}};
    map<int, int, RtcppReverseLess> Reverse{{2, 20}, {3, 30}, {4, 40}};
    const int *Kept = &Reverse.find(3)->second;
    Unique.merge(Reverse);
    RTCPP_CHECK(Unique.size() == 5 && Reverse.size() == 1 && Reverse.begin()->second == 20 && &Unique.at(3) == Kept);
    RTCPP_CHECK(Unique._Rt_check_invariants() && Reverse._Rt_check_invariants());

    multimap<int, int> Multi{{2, 200}, {2, 201}, {9, 900}};
    Unique.merge(Multi);
    RTCPP_CHECK(Unique.size() == 6 && Multi.size() == 2 && Unique.at(9) == 900);
    multimap<int, int> Gather;
    Gather.merge(Unique);
    Gather.merge(std::move(Multi));
    RTCPP_CHECK(Gather.size() == 8 && Unique.empty() && Gather.count(2) == 3 && Gather._Rt_check_invariants());

    multiset<int> Bag{1, 1, 2};
    set<int> Distinct{1, 3};
    Distinct.merge(Bag);
    RTCPP_CHECK(Distinct.size() == 3 && Bag.size() == 2 && Bag.count(1) == 2);
    Bag.merge(Distinct);
    RTCPP_CHECK(Bag.size() == 5 && Distinct.empty() && Bag._Rt_check_invariants());
}

RTCPP_TEST(MapAllocators)
{
    RtcppAllocStats Stats;
    {
        using Alloc = RtcppAlloc<pair<const int, int>>;
        map<int, int, less<int>, Alloc> First({{1, 1}, {2, 2}}, Alloc(1, &Stats));
        RTCPP_CHECK(Stats.Live == 2);

        map<int, int, less<int>, Alloc> Second(std::move(First), Alloc(2, &Stats));
        RTCPP_CHECK(Second.get_allocator().Id == 2 && Second.size() == 2 && Second._Rt_check_invariants());

        map<int, int, less<int>, Alloc> Third(Alloc(3, &Stats));
        Third = Second;
        RTCPP_CHECK(Third.get_allocator().Id == 3 && Third == Second);
        Third = std::move(Second);
        RTCPP_CHECK(Third.get_allocator().Id == 3 && Third.size() == 2);
        map<int, int, less<int>, Alloc> Fourth(Third, Alloc(4, &Stats));
        RTCPP_CHECK(Fourth == Third && Fourth.get_allocator().Id == 4);

        using Propagating = RtcppAlloc<int, true, true, true>;
        set<int, less<int>, Propagating> Left({1, 2}, Propagating(5, &Stats));
        set<int, less<int>, Propagating> Right({3}, Propagating(6, &Stats));
        Left = Right;
        RTCPP_CHECK(Left.get_allocator().Id == 6 && Left == Right);
        set<int, less<int>, Propagating> Other({4, 5}, Propagating(7, &Stats));
        Left = std::move(Other);
        RTCPP_CHECK(Left.get_allocator().Id == 7 && Left.size() == 2 && Other.empty());
        Left.swap(Right);
        RTCPP_CHECK(Left.get_allocator().Id == 6 && Right.get_allocator().Id == 7 && Right.size() == 2);

        auto Handle = Right.extract(4);
        RTCPP_CHECK(Handle.get_allocator().Id == 7);
    }
    RTCPP_CHECK(Stats.Live == 0);
}

RTCPP_TEST(MapExceptionSafety)
{
    RtcppThrower::Live = 0;
    {
        set<RtcppThrower> Values;
        for (int Item = 0; Item < 50; ++Item)
            Values.emplace(Item);

        RtcppThrower::CopiesLeft = 30;
        bool Threw = false;
        try
        {
            set<RtcppThrower> Copy(Values);
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppThrower::CopiesLeft = -1;
        RTCPP_CHECK(Threw && Values.size() == 50);

        /* Copy assignment builds first, so the target survives a throw untouched */
        set<RtcppThrower> Target;
        Target.emplace(100);
        RtcppThrower::CopiesLeft = 10;
        Threw = false;
        try
        {
            Target = Values;
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppThrower::CopiesLeft = -1;
        RTCPP_CHECK(Threw && Target.size() == 1 && Target.begin()->Value == 100 && Target._Rt_check_invariants());

        RtcppThrower Extra(500);
        RtcppThrower::CopiesLeft = 0;
        Threw = false;
        try
        {
            Values.insert(Extra);
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppThrower::CopiesLeft = -1;
        RTCPP_CHECK(Threw && Values.size() == 50 && Values._Rt_check_invariants());
    }
    RTCPP_CHECK(RtcppThrower::Live == 0);
}

RTCPP_TEST(SetBasics)
{
    set<int> Values{5, 1, 3};
    RTCPP_CHECK(*Values.begin() == 1 && Values.size() == 3);
    RTCPP_CHECK(!Values.insert(3).second && Values.insert(4).second);
    auto Hinted = Values.insert(Values.end(), 9);
    auto Front = Values.emplace_hint(Values.begin(), 0);
    RTCPP_CHECK(*Hinted == 9 && Front == Values.begin());
    RTCPP_CHECK(Values.erase(5) == 1 && Values.count(5) == 0 && Values.contains(9));
    int Previous = -1;
    bool Ordered = true;
    for (int Value : Values)
    {
        Ordered = Ordered && Value > Previous;
        Previous = Value;
    }
    RTCPP_CHECK(Ordered && Values._Rt_check_invariants());

    set<int, greater<>> Down{1, 2, 3};
    RTCPP_CHECK(*Down.begin() == 3 && Down.value_comp()(3, 2));

    multiset<int> Repeat{2, 1, 2, 3, 2};
    RTCPP_CHECK(Repeat.count(2) == 3 && Repeat.size() == 5);
    auto Range = Repeat.equal_range(2);
    RTCPP_CHECK(distance(Range.first, Range.second) == 3);
    RTCPP_CHECK(Repeat.erase(2) == 3 && Repeat.size() == 2);
    multiset<int> Other = Repeat;
    Other.insert({7, 7});
    Other.swap(Repeat);
    RTCPP_CHECK(Repeat.size() == 4 && Other.size() == 2);

    multiset<int>::node_type Handle = Repeat.extract(7);
    RTCPP_CHECK(Handle.value() == 7 && Repeat.count(7) == 1);
    Repeat.insert(std::move(Handle));
    RTCPP_CHECK(Repeat.count(7) == 2 && Repeat._Rt_check_invariants());
}

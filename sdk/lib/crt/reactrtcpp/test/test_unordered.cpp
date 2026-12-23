/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <unordered_map> and <unordered_set>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <unordered_map>
#include <unordered_set>
#include <map>
#include <string>
#include <string_view>
#include <stdexcept>
#include <utility>
#include "rtcpptest.h"
#include "containertest.h"

using namespace std;

namespace
{
static_assert(forward_iterator<unordered_map<int, int>::iterator> && forward_iterator<unordered_set<int>::const_iterator>);
static_assert(forward_iterator<unordered_map<int, int>::local_iterator>);
static_assert(is_same_v<unordered_set<int>::iterator::reference, const int &>);
static_assert(is_convertible_v<unordered_map<int, int>::iterator, unordered_map<int, int>::const_iterator>);
static_assert(is_convertible_v<unordered_map<int, int>::local_iterator, unordered_map<int, int>::const_local_iterator>);
static_assert(is_nothrow_move_constructible_v<unordered_map<int, int>>);

/* Every key lands in one bucket, which stresses the chains */
struct RtcppCollidingHash
{
    size_t
    operator()(
        int) const noexcept
    {
        return 7;
    }
};

/* Weak hash that only looks at the low bits */
struct RtcppIdentityHash
{
    size_t
    operator()(
        int Value) const noexcept
    {
        return static_cast<size_t>(Value) * 64;
    }
};

struct RtcppTextHash
{
    using is_transparent = void;

    size_t
    operator()(
        string_view Text) const noexcept
    {
        size_t Result = 1469598103u;
        for (char Letter : Text)
            Result = (Result ^ static_cast<unsigned char>(Letter)) * 16777619u;
        return Result;
    }
};

struct RtcppThrowingHash
{
    static inline int CallsLeft = -1;

    size_t
    operator()(
        int Value) const
    {
        if (CallsLeft >= 0 && CallsLeft-- == 0)
            throw 7;
        return static_cast<size_t>(Value);
    }
};

struct RtcppThrowerHash
{
    size_t
    operator()(
        const RtcppThrower &Value) const noexcept
    {
        return static_cast<size_t>(Value.Value);
    }
};

template <class Unordered, class Ordered>
bool
RtcppSameContents(
    const Unordered &Hashed,
    const Ordered &Sorted)
{
    if (Hashed.size() != Sorted.size())
        return false;
    for (const auto &Item : Sorted)
    {
        auto Found = Hashed.find(Item.first);
        if (Found == Hashed.end() || Found->second != Item.second)
            return false;
    }
    size_t Walked = 0;
    for (auto Where = Hashed.begin(); Where != Hashed.end(); ++Where)
        ++Walked;
    return Walked == Sorted.size();
}

/* Equal keys must form one contiguous run in iteration order */
template <class Container>
bool
RtcppRunsAdjacent(
    const Container &Values)
{
    for (auto Where = Values.begin(); Where != Values.end(); ++Where)
    {
        auto Run = Values.equal_range(Where->first);
        if (Run.first != Where)
            continue;
        size_t Length = 0;
        for (auto Scan = Run.first; Scan != Run.second; ++Scan)
            ++Length;
        if (Length != Values.count(Where->first))
            return false;
    }
    return true;
}

template <class Item>
const auto &
RtcppKeyOf(
    const Item &Value)
{
    if constexpr (requires { Value.first; })
        return Value.first;
    else
        return Value;
}

template <class Container>
bool
RtcppBucketsConsistent(
    const Container &Values)
{
    size_t Total = 0;
    for (size_t Index = 0; Index < Values.bucket_count(); ++Index)
    {
        size_t Local = 0;
        for (auto Where = Values.begin(Index); Where != Values.end(Index); ++Where)
        {
            if (Values.bucket(RtcppKeyOf(*Where)) != Index)
                return false;
            ++Local;
        }
        if (Local != Values.bucket_size(Index))
            return false;
        Total += Local;
    }
    return Total == Values.size() && Values._Rt_check_invariants();
}
}

RTCPP_TEST(UnorderedBasics)
{
    unordered_map<int, string> Names;
    RTCPP_CHECK(Names.empty() && Names.begin() == Names.end() && Names.load_factor() == 0.0f && Names.find(1) == Names.end());

    Names[3] = "three";
    Names[1] = "one";
    auto [Where, Inserted] = Names.insert({2, "two"});
    RTCPP_CHECK(Inserted && Where->second == "two" && Names.size() == 3);
    RTCPP_CHECK(!Names.insert(pair<int, string>(2, "deux")).second && Names[2] == "two");
    RTCPP_CHECK(Names.emplace(4, "four").second && !Names.emplace(4, "x").second);
    RTCPP_CHECK(Names.emplace_hint(Names.begin(), 5, "five")->second == "five");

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

    string Spare = "spare";
    RTCPP_CHECK(!Names.try_emplace(1, std::move(Spare)).second && Spare == "spare");
    RTCPP_CHECK(Names.try_emplace(6, 2, 'z').first->second == "zz");
    RTCPP_CHECK(Names.try_emplace(Names.end(), 7, "seven")->first == 7);
    RTCPP_CHECK(!Names.insert_or_assign(6, "six").second && Names[6] == "six");
    RTCPP_CHECK(Names.insert_or_assign(Names.begin(), 8, "eight")->second == "eight");

    RTCPP_CHECK(Names.count(3) == 1 && Names.count(30) == 0 && Names.contains(8) && !Names.contains(9));
    auto Range = Names.equal_range(2);
    RTCPP_CHECK(Range.first->first == 2 && next(Range.first) == Range.second);
    RTCPP_CHECK(Names.equal_range(42).first == Names.end());

    RTCPP_CHECK(Names.erase(8) == 1 && Names.erase(8) == 0 && Names.size() == 7);
    auto After = Names.erase(Names.find(7));
    RTCPP_CHECK(Names.size() == 6 && (After == Names.end() || After->first != 7));
    Names.erase(Names.begin(), next(Names.begin(), 2));
    RTCPP_CHECK(Names.size() == 4 && RtcppBucketsConsistent(Names));

    unordered_map<int, string> Copy = Names;
    RTCPP_CHECK(Copy == Names && RtcppBucketsConsistent(Copy));
    unordered_map<int, string> Moved = std::move(Copy);
    RTCPP_CHECK(Moved == Names && Copy.empty() && Copy.begin() == Copy.end());
    Copy = {{9, "nine"}};
    Copy.swap(Moved);
    RTCPP_CHECK(Copy == Names && Moved.size() == 1 && Moved.at(9) == "nine");
    swap(Copy, Moved);
    RTCPP_CHECK(Moved == Names && Copy != Names);
    Moved = Copy;
    Copy = std::move(Moved);
    RTCPP_CHECK(Copy.size() == 1 && RtcppBucketsConsistent(Copy));
    Copy.clear();
    RTCPP_CHECK(Copy.empty() && Copy.begin() == Copy.end() && RtcppBucketsConsistent(Copy));
    Copy[1] = "again";
    RTCPP_CHECK(Copy.size() == 1);

    unordered_set<int> Numbers{5, 1, 3, 1};
    RTCPP_CHECK(Numbers.size() == 3 && Numbers.contains(5) && !Numbers.insert(3).second && Numbers.insert(4).second);
    RTCPP_CHECK(*Numbers.insert(Numbers.end(), 9) == 9 && *Numbers.emplace_hint(Numbers.begin(), 0) == 0);
    RTCPP_CHECK(Numbers.erase(5) == 1 && Numbers.size() == 5);
    RTCPP_CHECK(erase_if(Numbers, [](int Value) { return Value % 2 == 0; }) == 2 && Numbers.size() == 3);
    RTCPP_CHECK(erase_if(Names, [](const auto &Item) { return Item.first > 100; }) == 0);

    RTCPP_CHECK(Names.hash_function()(5) == hash<int>()(5) && Names.key_eq()(2, 2));
}

RTCPP_TEST(UnorderedHashPolicy)
{
    unordered_set<int> Values(100);
    RTCPP_CHECK(Values.bucket_count() >= 100 && Values.max_load_factor() == 1.0f && Values.max_bucket_count() >= Values.bucket_count());
    for (int Value = 0; Value < 1000; ++Value)
        Values.insert(Value);
    RTCPP_CHECK(Values.load_factor() <= Values.max_load_factor() && RtcppBucketsConsistent(Values));

    Values.max_load_factor(4.0f);
    Values.rehash(0);
    RTCPP_CHECK(Values.bucket_count() >= 250 && Values.load_factor() <= 4.0f && RtcppBucketsConsistent(Values));
    Values.max_load_factor(0.5f);
    Values.reserve(3000);
    RTCPP_CHECK(Values.bucket_count() >= 6000 && RtcppBucketsConsistent(Values));
    Values.rehash(10);
    RTCPP_CHECK(Values.bucket_count() >= 2000 && Values.size() == 1000 && RtcppBucketsConsistent(Values));

    unordered_set<int> Fresh;
    Fresh.reserve(50);
    RTCPP_CHECK(Fresh.bucket_count() >= 50 && Fresh.empty());
}

RTCPP_TEST(UnorderedRehashStability)
{
    unordered_map<int, int> Values;
    for (int Key = 0; Key < 64; ++Key)
        Values.emplace(Key, Key * 3);

    const int *Addresses[64];
    unordered_map<int, int>::iterator Iterators[64];
    for (int Key = 0; Key < 64; ++Key)
    {
        Iterators[Key] = Values.find(Key);
        Addresses[Key] = &Iterators[Key]->second;
    }

    /* Grow through many rehashes, then force a shrink and a big grow */
    for (int Key = 64; Key < 5000; ++Key)
        Values.emplace(Key, Key * 3);
    Values.rehash(100000);
    Values.max_load_factor(8.0f);
    Values.rehash(0);

    bool Stable = true;
    for (int Key = 0; Key < 64; ++Key)
        Stable = Stable && Iterators[Key]->first == Key && &Iterators[Key]->second == Addresses[Key] && Values.find(Key) == Iterators[Key];
    RTCPP_CHECK(Stable && RtcppBucketsConsistent(Values));

    /* Erasing some elements leaves iterators to the others valid */
    for (int Key = 0; Key < 64; Key += 2)
        Values.erase(Iterators[Key]);
    for (int Key = 1; Key < 64; Key += 2)
        Stable = Stable && Iterators[Key]->second == Key * 3;
    RTCPP_CHECK(Stable && Values.size() == 5000 - 32 && RtcppBucketsConsistent(Values));
}

RTCPP_TEST(UnorderedRandomDifferential)
{
    RtcppRng Rng{404};
    unordered_map<int, int> Values;
    unordered_map<int, int, RtcppCollidingHash> Colliding;
    unordered_map<int, int, RtcppIdentityHash> Weak;
    map<int, int> Model;
    bool Good = true;

    for (int Step = 0; Step < 5000 && Good; ++Step)
    {
        const int Key = static_cast<int>(Rng.Below(Step < 2500 ? 400u : 120u));
        const int Value = static_cast<int>(Rng.Below(100000));

        switch (Rng.Below(7))
        {
        case 0:
        case 1: {
            const bool Fresh = Model.insert({Key, Value}).second;
            Good = Values.insert({Key, Value}).second == Fresh && Colliding.insert({Key, Value}).second == Fresh &&
                   Weak.emplace(Key, Value).second == Fresh;
            break;
        }
        case 2: {
            Model[Key] = Value;
            Values[Key] = Value;
            Colliding.insert_or_assign(Key, Value);
            Weak[Key] = Value;
            break;
        }
        case 3: {
            const size_t Gone = Model.erase(Key);
            Good = Values.erase(Key) == Gone && Colliding.erase(Key) == Gone && Weak.erase(Key) == Gone;
            break;
        }
        case 4: {
            /* Erase through an iterator */
            auto Found = Values.find(Key);
            if (Found != Values.end())
            {
                Values.erase(Found);
                Colliding.erase(Colliding.find(Key));
                Weak.erase(Weak.find(Key));
                Model.erase(Key);
            }
            break;
        }
        case 5: {
            /* Extract, rekey and reinsert */
            auto Handle = Values.extract(Key);
            Good = Handle.empty() == !Model.contains(Key);
            if (!Handle.empty())
            {
                const int Kept = Handle.mapped();
                const int NewKey = Key + 1000;
                Handle.key() = NewKey;
                auto Result = Values.insert(std::move(Handle));
                Good = Good && Result.inserted == !Model.contains(NewKey);
                Model.erase(Key);
                Model.insert({NewKey, Kept});
                auto Other = Colliding.extract(Key);
                Other.key() = NewKey;
                Colliding.insert(std::move(Other));
                auto Third = Weak.extract(Key);
                Third.key() = NewKey;
                Weak.insert(Weak.begin(), std::move(Third));
            }
            break;
        }
        default: {
            const unsigned Choice = Rng.Below(3);
            if (Choice == 0)
                Values.rehash(Rng.Below(2000));
            else if (Choice == 1)
                Weak.reserve(Rng.Below(800));
            else
                Colliding.max_load_factor(Rng.Below(2) ? 0.5f : 2.0f);
            break;
        }
        }
        Good = Good && RtcppSameContents(Values, Model) && RtcppSameContents(Colliding, Model) && RtcppSameContents(Weak, Model);
        if (Step % 50 == 0)
            Good = Good && RtcppBucketsConsistent(Values) && RtcppBucketsConsistent(Colliding) && RtcppBucketsConsistent(Weak);
        else
            Good = Good && Values._Rt_check_invariants() && Colliding._Rt_check_invariants() && Weak._Rt_check_invariants();
    }
    RTCPP_CHECK(Good);
}

RTCPP_TEST(UnorderedMultiDifferential)
{
    RtcppRng Rng{77};
    unordered_multimap<int, int> Values;
    unordered_multimap<int, int, RtcppCollidingHash> Colliding;
    multimap<int, int> Model;
    bool Good = true;
    int Serial = 0;

    for (int Step = 0; Step < 4000 && Good; ++Step)
    {
        const int Key = static_cast<int>(Rng.Below(60));
        switch (Rng.Below(5))
        {
        case 0:
        case 1:
            ++Serial;
            Model.insert({Key, Serial});
            Values.insert({Key, Serial});
            Colliding.emplace(Key, Serial);
            break;
        case 2: {
            /* Hint at an equal element keeps the new one next to it */
            ++Serial;
            Model.insert({Key, Serial});
            auto Hint = Values.find(Key);
            auto Placed = Values.emplace_hint(Hint, Key, Serial);
            Good = Hint == Values.end() || next(Placed) == Hint;
            Colliding.insert(Colliding.find(Key), {Key, Serial});
            break;
        }
        case 3: {
            const size_t Gone = Model.erase(Key);
            Good = Values.erase(Key) == Gone && Colliding.erase(Key) == Gone;
            break;
        }
        default: {
            auto Handle = Values.extract(Key);
            if (!Handle.empty())
            {
                Values.insert(std::move(Handle));
                if (Rng.Below(4) == 0)
                    Values.rehash(Rng.Below(256));
            }
            break;
        }
        }

        Good = Good && Values.size() == Model.size() && Colliding.size() == Model.size();
        for (int Probe = 0; Probe < 60 && Good; Probe += 7)
            Good = Values.count(Probe) == Model.count(Probe) && Colliding.count(Probe) == Model.count(Probe);
        Good = Good && Values._Rt_check_invariants() && Colliding._Rt_check_invariants();
        if (Step % 100 == 0)
        {
            Good = Good && RtcppRunsAdjacent(Values) && RtcppRunsAdjacent(Colliding) && RtcppBucketsConsistent(Values);

            /* Every mapped value is present exactly once */
            for (const auto &Item : Model)
            {
                auto Run = Values.equal_range(Item.first);
                size_t Hits = 0;
                for (auto Scan = Run.first; Scan != Run.second; ++Scan)
                    Hits += Scan->second == Item.second ? 1 : 0;
                Good = Good && Hits == 1;
            }
        }
    }
    RTCPP_CHECK(Good);
}

RTCPP_TEST(UnorderedEquality)
{
    unordered_multiset<int> Left{1, 2, 2, 3, 3, 3};
    unordered_multiset<int> Right{3, 2, 3, 1, 3, 2};
    unordered_multiset<int> Different{1, 2, 3, 3, 3, 3};
    RTCPP_CHECK(Left == Right && Left != Different);

    unordered_multimap<int, int> MapLeft{{1, 10}, {1, 11}, {2, 20}};
    unordered_multimap<int, int> MapRight{{2, 20}, {1, 11}, {1, 10}};
    unordered_multimap<int, int> MapOther{{2, 20}, {1, 11}, {1, 11}};
    RTCPP_CHECK(MapLeft == MapRight && MapLeft != MapOther);

    unordered_map<int, int> One{{1, 1}, {2, 2}};
    unordered_map<int, int> Two{{2, 2}, {1, 1}};
    unordered_map<int, int> Three{{2, 2}, {1, 3}};
    RTCPP_CHECK(One == Two && One != Three);
    Two.rehash(500);
    RTCPP_CHECK(One == Two);
}

RTCPP_TEST(UnorderedTransparent)
{
    unordered_map<string, int, RtcppTextHash, equal_to<>> Lookup{{"alpha", 1}, {"beta", 2}};
    RTCPP_CHECK(Lookup.find("beta")->second == 2 && Lookup.find(string_view("alpha"))->second == 1);
    RTCPP_CHECK(Lookup.count("alpha") == 1 && Lookup.contains("beta") && !Lookup.contains("gamma"));
    auto Range = Lookup.equal_range("alpha");
    RTCPP_CHECK(Range.first != Lookup.end() && next(Range.first) == Range.second);

    unordered_multiset<string, RtcppTextHash, equal_to<>> Words{"x", "x", "y"};
    RTCPP_CHECK(Words.count("x") == 2 && Words.contains(string_view("y")));
}

RTCPP_TEST(UnorderedNodeHandles)
{
    unordered_map<int, string> Source{{1, "a"}, {2, "b"}, {3, "c"}};
    auto Handle = Source.extract(2);
    RTCPP_CHECK(Handle.key() == 2 && Handle.mapped() == "b" && Source.size() == 2 && Source.extract(99).empty());

    const string *Address = &Handle.mapped();
    Handle.key() = 1;
    auto Result = Source.insert(std::move(Handle));
    RTCPP_CHECK(!Result.inserted && Result.position->first == 1 && Result.node.mapped() == "b");

    /* The hinted form leaves a rejected handle with the caller */
    auto Position = Source.insert(Source.begin(), std::move(Result.node));
    RTCPP_CHECK(Position->first == 1 && !Result.node.empty());
    Result.node.key() = 7;
    Position = Source.insert(Source.begin(), std::move(Result.node));
    RTCPP_CHECK(Position->first == 7 && &Position->second == Address && Result.node.empty());

    unordered_multimap<int, string> Many;
    Many.insert(Source.extract(Source.begin()));
    Many.insert(Many.begin(), Source.extract(Source.begin()));
    RTCPP_CHECK(Many.size() == 2 && Source.size() == 1);

    unordered_set<int> Numbers{1, 2};
    auto SetHandle = Numbers.extract(1);
    SetHandle.value() = 5;
    RTCPP_CHECK(Numbers.insert(std::move(SetHandle)).inserted && Numbers.contains(5));

    /* merge between hashers and between unique and multi containers */
    unordered_map<int, int> Unique{{1, 1}, {2, 2}};
    unordered_map<int, int, RtcppIdentityHash> Weak{{2, 20}, {3, 30}};
    const int *Kept = &Weak.at(3);
    Unique.merge(Weak);
    RTCPP_CHECK(Unique.size() == 3 && Weak.size() == 1 && &Unique.at(3) == Kept && Unique.at(2) == 2);
    RTCPP_CHECK(RtcppBucketsConsistent(Unique) && RtcppBucketsConsistent(Weak));

    unordered_multimap<int, int> Multi{{2, 200}, {2, 201}, {9, 900}};
    Unique.merge(Multi);
    RTCPP_CHECK(Unique.size() == 4 && Multi.size() == 2);
    unordered_multimap<int, int, RtcppCollidingHash> Gather;
    Gather.merge(Unique);
    Gather.merge(std::move(Multi));
    RTCPP_CHECK(Gather.size() == 6 && Unique.empty() && Gather.count(2) == 3 && RtcppRunsAdjacent(Gather) && Gather._Rt_check_invariants());

    unordered_multiset<int> Bag{1, 1, 2};
    unordered_set<int> Distinct{1, 3};
    Distinct.merge(Bag);
    RTCPP_CHECK(Distinct.size() == 3 && Bag.size() == 2 && Bag.count(1) == 2);
    Bag.merge(std::move(Distinct));
    RTCPP_CHECK(Bag.size() == 5 && Distinct.empty() && Bag.count(1) == 3);
}

RTCPP_TEST(UnorderedAllocators)
{
    RtcppAllocStats Stats;
    {
        using Alloc = RtcppAlloc<pair<const int, int>>;
        using Table = unordered_map<int, int, hash<int>, equal_to<int>, Alloc>;
        Table First({{1, 1}, {2, 2}}, 0, Alloc(1, &Stats));
        RTCPP_CHECK(Stats.Live > 2);

        Table Second(std::move(First), Alloc(2, &Stats));
        RTCPP_CHECK(Second.get_allocator().Id == 2 && Second.size() == 2 && RtcppBucketsConsistent(Second));
        Table Third(Alloc(3, &Stats));
        Third = Second;
        RTCPP_CHECK(Third.get_allocator().Id == 3 && Third == Second);
        Third = std::move(Second);
        RTCPP_CHECK(Third.get_allocator().Id == 3 && Third.size() == 2 && RtcppBucketsConsistent(Third));
        Table Fourth(Third, Alloc(4, &Stats));
        RTCPP_CHECK(Fourth == Third && Fourth.get_allocator().Id == 4);

        using Propagating = RtcppAlloc<int, true, true, true>;
        using Set = unordered_set<int, hash<int>, equal_to<int>, Propagating>;
        Set Left({1, 2}, 0, Propagating(5, &Stats));
        Set Right({3}, 0, Propagating(6, &Stats));
        Left = Right;
        RTCPP_CHECK(Left.get_allocator().Id == 6 && Left == Right);
        Set Other({4, 5}, 0, Propagating(7, &Stats));
        Left = std::move(Other);
        RTCPP_CHECK(Left.get_allocator().Id == 7 && Left.size() == 2 && Other.empty());
        Left.swap(Right);
        RTCPP_CHECK(Left.get_allocator().Id == 6 && Right.get_allocator().Id == 7 && Right.size() == 2);
        RTCPP_CHECK(Right.extract(4).get_allocator().Id == 7);
    }
    RTCPP_CHECK(Stats.Live == 0);
}

RTCPP_TEST(UnorderedExceptionSafety)
{
    RtcppThrower::Live = 0;
    {
        unordered_set<RtcppThrower, RtcppThrowerHash> Values;
        for (int Item = 0; Item < 40; ++Item)
            Values.emplace(Item);

        RtcppThrower::CopiesLeft = 20;
        bool Threw = false;
        try
        {
            unordered_set<RtcppThrower, RtcppThrowerHash> Copy(Values);
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppThrower::CopiesLeft = -1;
        RTCPP_CHECK(Threw && Values.size() == 40);

        unordered_set<RtcppThrower, RtcppThrowerHash> Target;
        Target.emplace(100);
        RtcppThrower::CopiesLeft = 5;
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
        RTCPP_CHECK(Threw && Target.size() == 1 && Target.contains(RtcppThrower(100)));
    }
    RTCPP_CHECK(RtcppThrower::Live == 0);

    /* A hasher that throws leaves the container as it was */
    unordered_multiset<int, RtcppThrowingHash> Hashed{1, 2, 3};
    RtcppThrowingHash::CallsLeft = 0;
    bool Threw = false;
    try
    {
        Hashed.insert(4);
    }
    catch (int)
    {
        Threw = true;
    }
    RtcppThrowingHash::CallsLeft = -1;
    RTCPP_CHECK(Threw && Hashed.size() == 3 && Hashed._Rt_check_invariants());
}

RTCPP_TEST(UnorderedGuides)
{
    pair<int, double> Raw[] = {{1, 1.0}, {2, 2.0}};
    unordered_map FromRange(begin(Raw), end(Raw));
    static_assert(is_same_v<decltype(FromRange), unordered_map<int, double>>);
    unordered_map FromList{pair{1, 'a'}};
    static_assert(is_same_v<decltype(FromList), unordered_map<int, char>>);
    unordered_map WithHash(begin(Raw), end(Raw), 8, RtcppIdentityHash());
    static_assert(is_same_v<decltype(WithHash), unordered_map<int, double, RtcppIdentityHash>>);
    unordered_multimap MultiFrom(begin(Raw), end(Raw));
    static_assert(is_same_v<decltype(MultiFrom), unordered_multimap<int, double>>);
    unordered_set SetFrom{1, 2, 3};
    static_assert(is_same_v<decltype(SetFrom), unordered_set<int>>);
    int Ints[] = {1, 2};
    unordered_multiset MultiSetFrom(begin(Ints), end(Ints), 4, RtcppIdentityHash());
    static_assert(is_same_v<decltype(MultiSetFrom), unordered_multiset<int, RtcppIdentityHash>>);
    RTCPP_CHECK(FromRange.size() == 2 && WithHash.size() == 2 && SetFrom.size() == 3 && MultiSetFrom.size() == 2);
}

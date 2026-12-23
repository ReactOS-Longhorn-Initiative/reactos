/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <memory>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <memory>
#include "rtcpptest.h"

using namespace std;

/* Test types stay file local, so equally named types in other test files cannot collide */
namespace
{
int RtcppLive;

struct RtcppTracked
{
    int Value;

    RtcppTracked(int Initial = 0) : Value(Initial) { RtcppLive++; }
    RtcppTracked(const RtcppTracked &Other) : Value(Other.Value) { RtcppLive++; }
    virtual ~RtcppTracked() { RtcppLive--; }
};

struct RtcppDerived : RtcppTracked
{
    RtcppDerived() : RtcppTracked(7) {}
};

struct RtcppSelf : enable_shared_from_this<RtcppSelf>
{
    int Tag = 3;
};

struct RtcppThrowAt
{
    static inline int Countdown;

    RtcppThrowAt()
    {
        if (--Countdown == 0)
            throw 1;
        RtcppLive++;
    }
    ~RtcppThrowAt() { RtcppLive--; }
};

}

/* allocator and construct_at work in constant evaluation */
constexpr int
RtcppConstexprAllocate()
{
    allocator<int> Allocator;
    int *Block = Allocator.allocate(4);
    for (int Index = 0; Index < 4; Index++)
        std::construct_at(Block + Index, Index * 2);
    int Sum = Block[0] + Block[1] + Block[2] + Block[3];
    std::destroy(Block, Block + 4);
    Allocator.deallocate(Block, 4);
    return Sum;
}
static_assert(RtcppConstexprAllocate() == 12);

static_assert(is_same_v<allocator_traits<allocator<int>>::rebind_alloc<char>, allocator<char>>);
static_assert(is_same_v<pointer_traits<int *>::rebind<long>, long *> && is_same_v<allocator_traits<allocator<int>>::size_type, size_t>);
static_assert(sizeof(unique_ptr<int>) == sizeof(int *) && sizeof(shared_ptr<int>) == 2 * sizeof(void *));

RTCPP_TEST(UniquePtr)
{
    {
        unique_ptr<RtcppTracked> Owner = make_unique<RtcppTracked>(5);
        unique_ptr<RtcppTracked> Moved = std::move(Owner);
        RTCPP_CHECK(!Owner && Moved->Value == 5 && RtcppLive == 1);

        unique_ptr<RtcppTracked> Base(new RtcppDerived());
        RTCPP_CHECK(Base->Value == 7 && RtcppLive == 2);
        Base.reset();
        RTCPP_CHECK(RtcppLive == 1);

        auto Array = make_unique<RtcppTracked[]>(3);
        RTCPP_CHECK(RtcppLive == 4 && Array[2].Value == 0);
    }
    RTCPP_CHECK(RtcppLive == 0);

    int Deleted = 0;
    {
        auto Counter = [&Deleted](int *Pointer) { Deleted++; delete Pointer; };
        unique_ptr<int, decltype(Counter)> Custom(new int(1), Counter);
        RTCPP_CHECK(*Custom == 1 && Custom != nullptr);
    }
    RTCPP_CHECK(Deleted == 1);
}

RTCPP_TEST(SharedPtr)
{
    {
        shared_ptr<RtcppTracked> First = make_shared<RtcppTracked>(9);
        shared_ptr<RtcppTracked> Second = First;
        weak_ptr<RtcppTracked> Watcher = First;

        RTCPP_CHECK(First.use_count() == 2 && !Watcher.expired() && Watcher.lock()->Value == 9);
        First.reset();
        Second.reset();
        RTCPP_CHECK(Watcher.expired() && !Watcher.lock() && RtcppLive == 0);

        bool Threw = false;
        try
        {
            shared_ptr<RtcppTracked> Bad(Watcher);
        }
        catch (const bad_weak_ptr &)
        {
            Threw = true;
        }
        RTCPP_CHECK(Threw);
    }

    {
        shared_ptr<RtcppTracked> Base = make_shared<RtcppDerived>();
        shared_ptr<RtcppDerived> Down = static_pointer_cast<RtcppDerived>(Base);
        shared_ptr<RtcppDerived> Dynamic = dynamic_pointer_cast<RtcppDerived>(Base);
        shared_ptr<int> Alias(Base, &Base->Value);

        RTCPP_CHECK(Down.get() == Dynamic.get());
        RTCPP_CHECK(*Alias == 7);
        RTCPP_CHECK(Base.use_count() == 4);
        RTCPP_CHECK(!Base.owner_before(Alias) && !Alias.owner_before(Base));
    }
    RTCPP_CHECK(RtcppLive == 0);

    {
        shared_ptr<RtcppSelf> Owner(new RtcppSelf());
        shared_ptr<RtcppSelf> Again = Owner->shared_from_this();
        RTCPP_CHECK(Again == Owner && Owner.use_count() == 2 && Owner->weak_from_this().lock()->Tag == 3);
    }

    int Deleted = 0;
    {
        auto Counter = [&Deleted](int *Pointer) { Deleted++; delete Pointer; };
        shared_ptr<int> Custom(new int(4), Counter);
        RTCPP_CHECK(get_deleter<decltype(Counter)>(Custom) != nullptr && get_deleter<int>(Custom) == nullptr);

        unique_ptr<RtcppTracked> Unique = make_unique<RtcppTracked>(2);
        shared_ptr<RtcppTracked> FromUnique = std::move(Unique);
        RTCPP_CHECK(!Unique && FromUnique->Value == 2);
    }
    RTCPP_CHECK(Deleted == 1 && RtcppLive == 0);

    {
        shared_ptr<RtcppTracked[]> Array = make_shared<RtcppTracked[]>(4, RtcppTracked(6));
        RTCPP_CHECK(RtcppLive == 4 && Array[3].Value == 6);

        shared_ptr<int[2][3]> Grid = make_shared<int[2][3]>();
        RTCPP_CHECK(Grid[1][2] == 0);

        shared_ptr<int[][2]> Pairs = make_shared<int[][2]>(3, { 1, 2 });
        RTCPP_CHECK(Pairs[2][0] == 1 && Pairs[2][1] == 2);
    }
    RTCPP_CHECK(RtcppLive == 0);

    shared_ptr<int> Atomic = make_shared<int>(1);
    shared_ptr<int> Expected = Atomic;
    RTCPP_CHECK(atomic_compare_exchange_strong(&Atomic, &Expected, make_shared<int>(2)) && *atomic_load(&Atomic) == 2);
}

RTCPP_TEST(UninitializedAlgorithms)
{
    alignas(RtcppThrowAt) unsigned char Storage[sizeof(RtcppThrowAt) * 5];
    RtcppThrowAt *Slots = reinterpret_cast<RtcppThrowAt *>(Storage);
    bool Threw = false;

    RtcppThrowAt::Countdown = 4;
    try
    {
        uninitialized_default_construct_n(Slots, 5);
    }
    catch (int)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw && RtcppLive == 0);

    int Source[] = { 1, 2, 3 };
    int Target[3];
    RTCPP_CHECK(uninitialized_copy(Source, Source + 3, Target) == Target + 3 && Target[2] == 3);

    alignas(RtcppTracked) unsigned char Objects[sizeof(RtcppTracked) * 2];
    auto *Tracked = reinterpret_cast<RtcppTracked *>(Objects);
    ranges::uninitialized_fill(Tracked, Tracked + 2, RtcppTracked(8));
    RTCPP_CHECK(RtcppLive == 2 && Tracked[1].Value == 8);
    ranges::destroy(Tracked, Tracked + 2);
    RTCPP_CHECK(RtcppLive == 0);
}

namespace
{
struct RtcppUsesAlloc
{
    using allocator_type = allocator<int>;
    bool GotAllocator = false;

    RtcppUsesAlloc(allocator_arg_t, const allocator_type &, int) : GotAllocator(true) {}
};
}

RTCPP_TEST(UsesAllocator)
{
    allocator<int> Allocator;
    auto Built = make_obj_using_allocator<RtcppUsesAlloc>(Allocator, 5);
    auto Pair = make_obj_using_allocator<pair<int, RtcppUsesAlloc>>(Allocator, 1, 2);

    RTCPP_CHECK(Built.GotAllocator && Pair.second.GotAllocator && Pair.first == 1);

    char Buffer[64];
    void *Pointer = Buffer + 1;
    size_t Space = sizeof(Buffer) - 1;
    RTCPP_CHECK(align(16, 8, Pointer, Space) != nullptr && (reinterpret_cast<uintptr_t>(Pointer) & 15) == 0);
}

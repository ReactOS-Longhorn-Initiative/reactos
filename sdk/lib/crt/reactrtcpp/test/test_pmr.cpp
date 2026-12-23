/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <memory_resource>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <memory_resource>
#include <cstdint>
#include <new>
#include <string>
#include <thread>
#include <vector>
#include "rtcpptest.h"

using namespace std;

namespace
{
/* Forwards to new_delete_resource and counts what passes through */
class RtcppCountingResource : public pmr::memory_resource
{
public:
    size_t Allocations = 0;
    size_t Deallocations = 0;
    size_t LiveBytes = 0;

private:
    void *
    do_allocate(
        size_t Bytes,
        size_t Alignment) override
    {
        Allocations++;
        LiveBytes += Bytes;
        return pmr::new_delete_resource()->allocate(Bytes, Alignment);
    }

    void
    do_deallocate(
        void *Pointer,
        size_t Bytes,
        size_t Alignment) override
    {
        Deallocations++;
        LiveBytes -= Bytes;
        pmr::new_delete_resource()->deallocate(Pointer, Bytes, Alignment);
    }

    bool
    do_is_equal(
        const pmr::memory_resource &Other) const noexcept override
    {
        return this == &Other;
    }
};

bool
RtcppAligned(
    const void *Pointer,
    size_t Alignment)
{
    return (reinterpret_cast<uintptr_t>(Pointer) & (Alignment - 1)) == 0;
}

struct RtcppTracked
{
    static inline int Live = 0;
    int Value;

    explicit RtcppTracked(int Initial) : Value(Initial) { Live++; }
    ~RtcppTracked() { Live--; }
};

struct RtcppThrowing
{
    explicit RtcppThrowing(int) { throw 7; }
};
}

RTCPP_TEST(PmrGlobalResources)
{
    pmr::memory_resource *NewDelete = pmr::new_delete_resource();
    pmr::memory_resource *Null = pmr::null_memory_resource();

    RTCPP_CHECK(NewDelete != nullptr && Null != nullptr && NewDelete != Null);
    RTCPP_CHECK(*NewDelete == *NewDelete);
    RTCPP_CHECK(!(*NewDelete == *Null));
    RTCPP_CHECK(pmr::new_delete_resource() == NewDelete);

    void *Block = NewDelete->allocate(100, 64);
    RTCPP_CHECK(RtcppAligned(Block, 64));
    NewDelete->deallocate(Block, 100, 64);
    Block = NewDelete->allocate(24);
    RTCPP_CHECK(Block != nullptr);
    NewDelete->deallocate(Block, 24);

    bool Threw = false;
    try
    {
        (void)Null->allocate(1);
    }
    catch (const bad_alloc &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);
    Null->deallocate(nullptr, 1);

    RTCPP_CHECK(pmr::get_default_resource() == NewDelete);
    RtcppCountingResource Counting;
    RTCPP_CHECK(pmr::set_default_resource(&Counting) == NewDelete);
    RTCPP_CHECK(pmr::get_default_resource() == &Counting);
    {
        pmr::polymorphic_allocator<int> Default;
        RTCPP_CHECK(Default.resource() == &Counting);
        int *Numbers = Default.allocate(4);
        Default.deallocate(Numbers, 4);
    }
    RTCPP_CHECK(Counting.Allocations == 1 && Counting.Deallocations == 1);
    RTCPP_CHECK(pmr::set_default_resource(nullptr) == &Counting);
    RTCPP_CHECK(pmr::get_default_resource() == NewDelete);
}

RTCPP_TEST(PmrPolymorphicAllocator)
{
    RtcppCountingResource Counting;
    pmr::polymorphic_allocator<int> Ints(&Counting);
    pmr::polymorphic_allocator<double> Doubles(Ints);
    pmr::polymorphic_allocator<> Bytes(&Counting);

    static_assert(is_same_v<pmr::polymorphic_allocator<>::value_type, byte>);
    RTCPP_CHECK(Doubles.resource() == &Counting);
    RTCPP_CHECK(Ints == Doubles);
    RTCPP_CHECK(!(Ints != Doubles));
    RTCPP_CHECK(!(Ints == pmr::polymorphic_allocator<int>(pmr::new_delete_resource())));

    double *Values = Doubles.allocate(3);
    RTCPP_CHECK(RtcppAligned(Values, alignof(double)));
    Doubles.deallocate(Values, 3);

    void *Raw = Bytes.allocate_bytes(40, 32);
    RTCPP_CHECK(RtcppAligned(Raw, 32));
    Bytes.deallocate_bytes(Raw, 40, 32);

    long long *Objects = Bytes.allocate_object<long long>(5);
    Bytes.deallocate_object(Objects, 5);

    RtcppTracked *Tracked = Bytes.new_object<RtcppTracked>(42);
    RTCPP_CHECK(Tracked->Value == 42 && RtcppTracked::Live == 1);
    Bytes.delete_object(Tracked);
    RTCPP_CHECK(RtcppTracked::Live == 0);

    const size_t Before = Counting.LiveBytes;
    bool Caught = false;
    try
    {
        (void)Bytes.new_object<RtcppThrowing>(1);
    }
    catch (int)
    {
        Caught = true;
    }
    RTCPP_CHECK(Caught && Counting.LiveBytes == Before);

    bool TooLong = false;
    try
    {
        (void)Ints.allocate(static_cast<size_t>(-1) / 2);
    }
    catch (const bad_array_new_length &)
    {
        TooLong = true;
    }
    RTCPP_CHECK(TooLong);

    RTCPP_CHECK(Ints.select_on_container_copy_construction().resource() == pmr::get_default_resource());
    RTCPP_CHECK(Counting.LiveBytes == 0);
    RTCPP_CHECK(Counting.Allocations == Counting.Deallocations);
}

RTCPP_TEST(PmrMonotonicBuffer)
{
    RtcppCountingResource Counting;
    alignas(16) unsigned char Storage[256];

    {
        pmr::monotonic_buffer_resource Arena(Storage, sizeof(Storage), &Counting);
        RTCPP_CHECK(Arena.upstream_resource() == &Counting);

        void *First = Arena.allocate(10, 1);
        void *Second = Arena.allocate(8, 8);
        RTCPP_CHECK(First == Storage);
        RTCPP_CHECK(Second == Storage + 16);
        RTCPP_CHECK(Counting.Allocations == 0);

        Arena.deallocate(First, 10, 1);
        void *Third = Arena.allocate(200, 4);
        RTCPP_CHECK(Third == Storage + 24);
        RTCPP_CHECK(Counting.Allocations == 0);

        /* The initial buffer is used up, so this one comes from upstream */
        void *Fourth = Arena.allocate(100, 64);
        RTCPP_CHECK(Counting.Allocations == 1);
        RTCPP_CHECK(RtcppAligned(Fourth, 64));

        for (int Index = 0; Index < 1000; Index++)
            (void)Arena.allocate(24, 8);
        RTCPP_CHECK(Counting.Allocations > 1 && Counting.Allocations < 20);

        Arena.release();
        RTCPP_CHECK(Counting.LiveBytes == 0);
        RTCPP_CHECK(Arena.allocate(4, 4) == Storage);

        (void)Arena.allocate(1000, 8);
        RTCPP_CHECK(Counting.LiveBytes > 0);
    }
    RTCPP_CHECK(Counting.LiveBytes == 0);
    RTCPP_CHECK(Counting.Allocations == Counting.Deallocations);

    pmr::monotonic_buffer_resource Sized(64, &Counting);
    RTCPP_CHECK(Sized.allocate(0, 1) != nullptr);
    RTCPP_CHECK(Sized == Sized);
    pmr::monotonic_buffer_resource Other(&Counting);
    RTCPP_CHECK(!(Sized == Other));
}

RTCPP_TEST(PmrUnsynchronizedPool)
{
    RtcppCountingResource Counting;

    {
        pmr::unsynchronized_pool_resource Pool(pmr::pool_options{ 32, 512 }, &Counting);
        const pmr::pool_options Options = Pool.options();
        RTCPP_CHECK(Options.max_blocks_per_chunk == 32);
        RTCPP_CHECK(Options.largest_required_pool_block >= 512);
        RTCPP_CHECK(Pool.upstream_resource() == &Counting);

        /* A freed block is reused for the next request of its size */
        void *Block = Pool.allocate(24, 8);
        Pool.deallocate(Block, 24, 8);
        RTCPP_CHECK(Pool.allocate(24, 8) == Block);
        Pool.deallocate(Block, 24, 8);

        vector<void *> Blocks;
        vector<size_t> Sizes;
        for (size_t Index = 0; Index < 2000; Index++)
        {
            const size_t Size = 1 + (Index * 37) % 700;
            void *Pointer = Pool.allocate(Size, 8);
            RTCPP_CHECK(RtcppAligned(Pointer, 8));
            static_cast<unsigned char *>(Pointer)[0] = static_cast<unsigned char>(Index);
            static_cast<unsigned char *>(Pointer)[Size - 1] = static_cast<unsigned char>(Index);
            Blocks.push_back(Pointer);
            Sizes.push_back(Size);
        }

        bool Intact = true;
        for (size_t Index = 0; Index < Blocks.size(); Index++)
        {
            const unsigned char *Bytes = static_cast<const unsigned char *>(Blocks[Index]);
            if (Bytes[0] != static_cast<unsigned char>(Index) || Bytes[Sizes[Index] - 1] != static_cast<unsigned char>(Index))
                Intact = false;
        }
        RTCPP_CHECK(Intact);

        for (size_t Index = 0; Index < Blocks.size(); Index += 2)
            Pool.deallocate(Blocks[Index], Sizes[Index], 8);

        const size_t Upstream = Counting.Allocations;
        for (size_t Index = 0; Index < Blocks.size(); Index += 2)
        {
            if (Sizes[Index] <= 512)
                Blocks[Index] = Pool.allocate(Sizes[Index], 8);
            else
                Blocks[Index] = nullptr;
        }
        RTCPP_CHECK(Counting.Allocations == Upstream);

        void *Aligned = Pool.allocate(16, 256);
        RTCPP_CHECK(RtcppAligned(Aligned, 256));
        void *Page = Pool.allocate(10, 8192);
        RTCPP_CHECK(RtcppAligned(Page, 8192));

        /* Oversized blocks go straight upstream and come back on deallocate */
        const size_t Live = Counting.LiveBytes;
        void *Large = Pool.allocate(100000, 16);
        RTCPP_CHECK(Counting.LiveBytes > Live + 100000 - 1);
        Pool.deallocate(Large, 100000, 16);
        RTCPP_CHECK(Counting.LiveBytes == Live);

        (void)Pool.allocate(50000, 8);
        (void)Pool.allocate(60000, 32);
        Pool.release();
        RTCPP_CHECK(Counting.LiveBytes == 0);

        (void)Pool.allocate(8, 8);
        (void)Pool.allocate(70000, 8);
    }
    RTCPP_CHECK(Counting.LiveBytes == 0);
    RTCPP_CHECK(Counting.Allocations == Counting.Deallocations);

    pmr::unsynchronized_pool_resource Defaults;
    RTCPP_CHECK(Defaults.options().max_blocks_per_chunk > 0);
    RTCPP_CHECK(Defaults.upstream_resource() == pmr::get_default_resource());
}

RTCPP_TEST(PmrSynchronizedPool)
{
    RtcppCountingResource Counting;

    {
        pmr::synchronized_pool_resource Pool(&Counting);
        RTCPP_CHECK(Pool.upstream_resource() == &Counting);
        bool Failed[4] = {};

        vector<thread> Workers;
        for (int Worker = 0; Worker < 4; Worker++)
        {
            Workers.emplace_back([&Pool, &Failed, Worker]() {
                void *Blocks[64] = {};
                for (int Round = 0; Round < 200; Round++)
                {
                    for (int Index = 0; Index < 64; Index++)
                    {
                        const size_t Size = 8 + static_cast<size_t>((Index * 13 + Worker) % 300);
                        Blocks[Index] = Pool.allocate(Size, 8);
                        *static_cast<int *>(Blocks[Index]) = Worker * 1000 + Index;
                    }
                    for (int Index = 0; Index < 64; Index++)
                    {
                        const size_t Size = 8 + static_cast<size_t>((Index * 13 + Worker) % 300);
                        if (*static_cast<int *>(Blocks[Index]) != Worker * 1000 + Index)
                            Failed[Worker] = true;
                        Pool.deallocate(Blocks[Index], Size, 8);
                    }
                }
            });
        }

        for (thread &Worker : Workers)
            Worker.join();
        RTCPP_CHECK(!Failed[0] && !Failed[1] && !Failed[2] && !Failed[3]);

        Pool.release();
        RTCPP_CHECK(Counting.LiveBytes == 0);
        (void)Pool.allocate(32, 8);
    }
    RTCPP_CHECK(Counting.LiveBytes == 0);
}

RTCPP_TEST(PmrContainers)
{
    RtcppCountingResource Counting;

    {
        pmr::monotonic_buffer_resource Arena(&Counting);

        pmr::vector<int> Numbers(&Arena);
        for (int Index = 0; Index < 100; Index++)
            Numbers.push_back(Index);
        RTCPP_CHECK(Numbers.size() == 100 && Numbers[99] == 99);
        RTCPP_CHECK(Numbers.get_allocator().resource() == &Arena);

        pmr::string Text("a string long enough to leave the small buffer", &Arena);
        RTCPP_CHECK(Text.get_allocator().resource() == &Arena);
        RTCPP_CHECK(Text.size() == 46);

        /* Uses-allocator construction hands the vector's resource to each element */
        pmr::vector<pmr::string> Strings(&Arena);
        Strings.emplace_back("another string long enough to need the heap");
        Strings.push_back(Text);
        RTCPP_CHECK(Strings[0].get_allocator().resource() == &Arena);
        RTCPP_CHECK(Strings[1].get_allocator().resource() == &Arena);
        RTCPP_CHECK(Strings[1] == Text);

        pmr::deque<int> Queue(&Arena);
        Queue.push_front(1);
        Queue.push_back(2);
        RTCPP_CHECK(Queue.front() == 1 && Queue.back() == 2);

        pmr::list<int> Linked(&Arena);
        Linked.push_back(3);
        pmr::forward_list<int> Forward(&Arena);
        Forward.push_front(4);
        RTCPP_CHECK(Linked.front() == 3 && Forward.front() == 4);

        pmr::map<int, pmr::string> Map(&Arena);
        Map.emplace(1, "one");
        RTCPP_CHECK(Map.at(1) == "one");
        RTCPP_CHECK(Map.at(1).get_allocator().resource() == &Arena);
        pmr::multimap<int, int> MultiMap(&Arena);
        MultiMap.emplace(1, 1);
        MultiMap.emplace(1, 2);
        RTCPP_CHECK(MultiMap.count(1) == 2);

        pmr::set<int> Set(&Arena);
        Set.insert(5);
        pmr::multiset<int> MultiSet(&Arena);
        MultiSet.insert(5);
        MultiSet.insert(5);
        RTCPP_CHECK(Set.count(5) == 1 && MultiSet.count(5) == 2);

        pmr::unordered_map<int, int> Hash(&Arena);
        Hash[7] = 8;
        pmr::unordered_multimap<int, int> MultiHash(&Arena);
        MultiHash.emplace(1, 1);
        pmr::unordered_set<int> HashSet(&Arena);
        HashSet.insert(9);
        pmr::unordered_multiset<int> MultiHashSet(&Arena);
        MultiHashSet.insert(9);
        RTCPP_CHECK(Hash.at(7) == 8 && MultiHash.size() == 1 && HashSet.count(9) == 1 && MultiHashSet.size() == 1);

        pmr::wstring Wide(L"wide", &Arena);
        RTCPP_CHECK(Wide.size() == 4);
        RTCPP_CHECK(Counting.Allocations > 0);
    }
    RTCPP_CHECK(Counting.LiveBytes == 0);
}

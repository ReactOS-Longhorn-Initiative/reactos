/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Memory resources: the global ones, pools and the monotonic buffer
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <memory_resource>
#include <atomic>

namespace
{
    using std::pmr::memory_resource;

    class RtcppNewDeleteResource final : public memory_resource
    {
    public:
        constexpr RtcppNewDeleteResource() noexcept = default;

    private:
        void *
        do_allocate(
            std::size_t Bytes,
            std::size_t Alignment) override
        {
            if (Alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
                return ::operator new(Bytes, std::align_val_t(Alignment));
            return ::operator new(Bytes);
        }

        void
        do_deallocate(
            void *Pointer,
            std::size_t Bytes,
            std::size_t Alignment) override
        {
            if (Alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
                ::operator delete(Pointer, Bytes, std::align_val_t(Alignment));
            else
                ::operator delete(Pointer, Bytes);
        }

        bool
        do_is_equal(
            const memory_resource &Other) const noexcept override
        {
            return this == &Other;
        }
    };

    class RtcppNullResource final : public memory_resource
    {
    public:
        constexpr RtcppNullResource() noexcept = default;

    private:
        void *
        do_allocate(
            std::size_t,
            std::size_t) override
        {
            std::_Rt_throw_bad_alloc();
        }

        void
        do_deallocate(
            void *,
            std::size_t,
            std::size_t) override
        {
        }

        bool
        do_is_equal(
            const memory_resource &Other) const noexcept override
        {
            return this == &Other;
        }
    };

    /* Constant initialized and never destroyed, so other static objects can use them at any time */
    union RtcppGlobalResources
    {
        constexpr RtcppGlobalResources() noexcept : Both()
        {
        }

        ~RtcppGlobalResources()
        {
        }

        struct
        {
            RtcppNewDeleteResource NewDelete;
            RtcppNullResource Null;
        } Both;
    };

    constinit RtcppGlobalResources RtcppResources;

    /* Null stands for new_delete_resource() */
    constinit std::atomic<memory_resource *> RtcppDefaultResource{ nullptr };

    struct RTCPP_CHUNK_TRAILER
    {
        void *Next;
        void *Start;
        std::size_t Bytes;
        std::size_t Alignment;
    };

    /* Sits just before each block too large for the pools, so release can find and free it */
    struct RTCPP_LARGE_HEADER
    {
        RTCPP_LARGE_HEADER *Previous;
        RTCPP_LARGE_HEADER *Next;
        std::size_t Bytes;
        std::size_t Alignment;
    };

    constexpr std::size_t RtcppMaxChunkAlignment = 4096;
    constexpr std::size_t RtcppDefaultLargestBlock = 4096;
    constexpr std::size_t RtcppDefaultBlocksPerChunk = 4096;
    constexpr std::size_t RtcppMaxBlocksPerChunk = 65536;

    std::size_t
    RtcppRoundUp(
        std::size_t Value,
        std::size_t Alignment) noexcept
    {
        return (Value + Alignment - 1) & ~(Alignment - 1);
    }

    /* Index of the smallest power of two at least Value */
    std::size_t
    RtcppCeilLog2(
        std::size_t Value) noexcept
    {
        std::size_t Shift = 0;

        while ((static_cast<std::size_t>(1) << Shift) < Value)
            Shift++;
        return Shift;
    }

    /* Hands a chunk back to the upstream resource; the trailer sits at the end of the chunk */
    void
    RtcppFreeChunks(
        memory_resource *Upstream,
        void *Chunk) noexcept
    {
        while (Chunk)
        {
            RTCPP_CHUNK_TRAILER *Trailer = static_cast<RTCPP_CHUNK_TRAILER *>(Chunk);
            void *Next = Trailer->Next;

            Upstream->deallocate(Trailer->Start, Trailer->Bytes, Trailer->Alignment);
            Chunk = Next;
        }
    }

    std::size_t
    RtcppLargeAlignment(
        std::size_t Alignment) noexcept
    {
        return Alignment > alignof(RTCPP_LARGE_HEADER) ? Alignment : alignof(RTCPP_LARGE_HEADER);
    }

    std::size_t
    RtcppLargeOffset(
        std::size_t Alignment) noexcept
    {
        return RtcppRoundUp(sizeof(RTCPP_LARGE_HEADER), RtcppLargeAlignment(Alignment));
    }

    /* Power of two block size, as a shift, that fits Bytes at Alignment */
    std::size_t
    RtcppPoolShift(
        std::size_t Bytes,
        std::size_t Alignment) noexcept
    {
        std::size_t Needed = Bytes > Alignment ? Bytes : Alignment;
        std::size_t Shift = RtcppCeilLog2(Needed ? Needed : 1);

        return Shift < std::pmr::_Rt_pool_min_shift ? std::pmr::_Rt_pool_min_shift : Shift;
    }
}

std::pmr::memory_resource::~memory_resource() = default;

std::pmr::memory_resource *
std::pmr::new_delete_resource() noexcept
{
    return &RtcppResources.Both.NewDelete;
}

std::pmr::memory_resource *
std::pmr::null_memory_resource() noexcept
{
    return &RtcppResources.Both.Null;
}

std::pmr::memory_resource *
std::pmr::set_default_resource(
    memory_resource *Resource) noexcept
{
    memory_resource *Previous = RtcppDefaultResource.exchange(Resource, std::memory_order_acq_rel);

    return Previous ? Previous : new_delete_resource();
}

std::pmr::memory_resource *
std::pmr::get_default_resource() noexcept
{
    memory_resource *Current = RtcppDefaultResource.load(std::memory_order_acquire);

    return Current ? Current : new_delete_resource();
}

/* unsynchronized_pool_resource */

std::pmr::unsynchronized_pool_resource::unsynchronized_pool_resource(
    const pool_options &Options,
    memory_resource *Source) :
    _Upstream(Source), _Settings(Options)
{
    std::size_t Largest = _Settings.largest_required_pool_block;

    if (Largest == 0)
        Largest = RtcppDefaultLargestBlock;
    if (Largest > (static_cast<std::size_t>(1) << _Rt_pool_max_shift))
        Largest = static_cast<std::size_t>(1) << _Rt_pool_max_shift;

    std::size_t Shift = RtcppCeilLog2(Largest);
    if (Shift < _Rt_pool_min_shift)
        Shift = _Rt_pool_min_shift;

    _Pool_count = Shift - _Rt_pool_min_shift + 1;
    _Settings.largest_required_pool_block = static_cast<std::size_t>(1) << Shift;

    if (_Settings.max_blocks_per_chunk == 0)
        _Settings.max_blocks_per_chunk = RtcppDefaultBlocksPerChunk;
    if (_Settings.max_blocks_per_chunk > RtcppMaxBlocksPerChunk)
        _Settings.max_blocks_per_chunk = RtcppMaxBlocksPerChunk;
}

std::pmr::unsynchronized_pool_resource::~unsynchronized_pool_resource()
{
    release();
}

void
std::pmr::unsynchronized_pool_resource::release()
{
    for (std::size_t Index = 0; Index < _Pool_count; Index++)
    {
        RtcppFreeChunks(_Upstream, _Pools[Index]._Chunks);
        _Pools[Index] = _Rt_pool();
    }

    while (_Oversized)
    {
        RTCPP_LARGE_HEADER *Header = static_cast<RTCPP_LARGE_HEADER *>(_Oversized);
        const std::size_t Offset = RtcppLargeOffset(Header->Alignment);
        char *Start = reinterpret_cast<char *>(Header + 1) - Offset;

        _Oversized = Header->Next;
        _Upstream->deallocate(Start, Offset + Header->Bytes, RtcppLargeAlignment(Header->Alignment));
    }
}

void *
std::pmr::unsynchronized_pool_resource::do_allocate(
    size_t Bytes,
    size_t Alignment)
{
    const std::size_t Shift = RtcppPoolShift(Bytes, Alignment);

    if (Shift - _Rt_pool_min_shift >= _Pool_count || Alignment > RtcppMaxChunkAlignment)
    {
        const std::size_t Offset = RtcppLargeOffset(Alignment);
        char *Start = static_cast<char *>(_Upstream->allocate(Offset + Bytes, RtcppLargeAlignment(Alignment)));
        char *Block = Start + Offset;
        RTCPP_LARGE_HEADER *Header = reinterpret_cast<RTCPP_LARGE_HEADER *>(Block) - 1;

        Header->Bytes = Bytes;
        Header->Alignment = Alignment;
        Header->Previous = nullptr;
        Header->Next = static_cast<RTCPP_LARGE_HEADER *>(_Oversized);
        if (Header->Next)
            Header->Next->Previous = Header;
        _Oversized = Header;
        return Block;
    }

    _Rt_pool &Pool = _Pools[Shift - _Rt_pool_min_shift];
    if (Pool._Free)
    {
        void *Block = Pool._Free;
        Pool._Free = *static_cast<void **>(Block);
        return Block;
    }

    const std::size_t BlockSize = static_cast<std::size_t>(1) << Shift;
    std::size_t Blocks = Pool._Next_blocks;
    if (Blocks == 0)
    {
        Blocks = RtcppMaxChunkAlignment / BlockSize;
        if (Blocks == 0)
            Blocks = 1;
    }
    if (Blocks > _Settings.max_blocks_per_chunk)
        Blocks = _Settings.max_blocks_per_chunk;

    const std::size_t ChunkAlignment = BlockSize < RtcppMaxChunkAlignment ? BlockSize : RtcppMaxChunkAlignment;
    const std::size_t TrailerAlignment = ChunkAlignment > alignof(RTCPP_CHUNK_TRAILER) ? ChunkAlignment : alignof(RTCPP_CHUNK_TRAILER);
    const std::size_t ChunkBytes = Blocks * BlockSize + sizeof(RTCPP_CHUNK_TRAILER);
    char *Start = static_cast<char *>(_Upstream->allocate(ChunkBytes, TrailerAlignment));
    RTCPP_CHUNK_TRAILER *Trailer = reinterpret_cast<RTCPP_CHUNK_TRAILER *>(Start + Blocks * BlockSize);

    Trailer->Next = Pool._Chunks;
    Trailer->Start = Start;
    Trailer->Bytes = ChunkBytes;
    Trailer->Alignment = TrailerAlignment;
    Pool._Chunks = Trailer;

    /* The first block is the result, the others go on the free list */
    for (std::size_t Index = Blocks; Index-- > 1;)
    {
        void *Block = Start + Index * BlockSize;
        *static_cast<void **>(Block) = Pool._Free;
        Pool._Free = Block;
    }

    Pool._Next_blocks = Blocks * 2 < _Settings.max_blocks_per_chunk ? Blocks * 2 : _Settings.max_blocks_per_chunk;
    return Start;
}

void
std::pmr::unsynchronized_pool_resource::do_deallocate(
    void *Pointer,
    size_t Bytes,
    size_t Alignment)
{
    const std::size_t Shift = RtcppPoolShift(Bytes, Alignment);

    if (Shift - _Rt_pool_min_shift >= _Pool_count || Alignment > RtcppMaxChunkAlignment)
    {
        const std::size_t Offset = RtcppLargeOffset(Alignment);
        char *Block = static_cast<char *>(Pointer);
        RTCPP_LARGE_HEADER *Header = reinterpret_cast<RTCPP_LARGE_HEADER *>(Block) - 1;

        if (Header->Previous)
            Header->Previous->Next = Header->Next;
        else
            _Oversized = Header->Next;
        if (Header->Next)
            Header->Next->Previous = Header->Previous;

        _Upstream->deallocate(Block - Offset, Offset + Bytes, RtcppLargeAlignment(Alignment));
        return;
    }

    _Rt_pool &Pool = _Pools[Shift - _Rt_pool_min_shift];
    *static_cast<void **>(Pointer) = Pool._Free;
    Pool._Free = Pointer;
}

bool
std::pmr::unsynchronized_pool_resource::do_is_equal(
    const memory_resource &Other) const noexcept
{
    return this == &Other;
}

/* synchronized_pool_resource: the same pools behind a slim reader writer lock */

std::pmr::synchronized_pool_resource::~synchronized_pool_resource() = default;

void
std::pmr::synchronized_pool_resource::release()
{
    _Rt_srw_guard Guard(_Lock);

    _Inner.release();
}

void *
std::pmr::synchronized_pool_resource::do_allocate(
    size_t Bytes,
    size_t Alignment)
{
    _Rt_srw_guard Guard(_Lock);

    return _Inner.allocate(Bytes, Alignment);
}

void
std::pmr::synchronized_pool_resource::do_deallocate(
    void *Pointer,
    size_t Bytes,
    size_t Alignment)
{
    _Rt_srw_guard Guard(_Lock);

    _Inner.deallocate(Pointer, Bytes, Alignment);
}

bool
std::pmr::synchronized_pool_resource::do_is_equal(
    const memory_resource &Other) const noexcept
{
    return this == &Other;
}

/* monotonic_buffer_resource */

std::pmr::monotonic_buffer_resource::~monotonic_buffer_resource()
{
    release();
}

void
std::pmr::monotonic_buffer_resource::release()
{
    RtcppFreeChunks(_Upstream, _Chunks);
    _Chunks = nullptr;
    _Current = static_cast<char *>(_Initial_buffer);
    _Space = _Initial_space;
    _Next_size = _Initial_next;
}

void *
std::pmr::monotonic_buffer_resource::do_allocate(
    size_t Bytes,
    size_t Alignment)
{
    void *Pointer = _Current;
    std::size_t Space = _Space;

    if (Pointer && std::align(Alignment, Bytes, Pointer, Space))
    {
        _Current = static_cast<char *>(Pointer) + Bytes;
        _Space = Space - Bytes;
        return Pointer;
    }

    /* A new buffer from upstream with the trailer at its end; buffers grow geometrically */
    std::size_t Size = _Next_size > Bytes ? _Next_size : Bytes;
    Size = RtcppRoundUp(Size, alignof(RTCPP_CHUNK_TRAILER));

    const std::size_t ChunkAlignment = Alignment > alignof(RTCPP_CHUNK_TRAILER) ? Alignment : alignof(RTCPP_CHUNK_TRAILER);
    char *Start = static_cast<char *>(_Upstream->allocate(Size + sizeof(RTCPP_CHUNK_TRAILER), ChunkAlignment));
    RTCPP_CHUNK_TRAILER *Trailer = reinterpret_cast<RTCPP_CHUNK_TRAILER *>(Start + Size);

    Trailer->Next = _Chunks;
    Trailer->Start = Start;
    Trailer->Bytes = Size + sizeof(RTCPP_CHUNK_TRAILER);
    Trailer->Alignment = ChunkAlignment;
    _Chunks = Trailer;

    _Current = Start + Bytes;
    _Space = Size - Bytes;
    _Next_size = Size <= static_cast<std::size_t>(-1) / 2 ? Size * 2 : Size;
    return Start;
}

void
std::pmr::monotonic_buffer_resource::do_deallocate(
    void *,
    size_t,
    size_t)
{
}

bool
std::pmr::monotonic_buffer_resource::do_is_equal(
    const memory_resource &Other) const noexcept
{
    return this == &Other;
}

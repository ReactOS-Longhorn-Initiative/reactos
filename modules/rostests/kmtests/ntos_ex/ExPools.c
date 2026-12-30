/*
 * PROJECT:         ReactOS kernel-mode tests
 * LICENSE:         LGPLv2+ - See COPYING.LIB in the top level directory
 * PURPOSE:         Kernel-Mode Test Suite Pools test routines KM-Test
 * PROGRAMMER:      Aleksey Bragin <aleksey@reactos.org>
 */

#include <kmt_test.h>

#define NDEBUG
#include <debug.h>

#define TAG_POOLTEST 'tstP'

#define BASE_POOL_TYPE_MASK 3
#define QUOTA_POOL_MASK 8

static
LONG
GetRefCount(
    _In_ PVOID Object)
{
    POBJECT_HEADER Header = OBJECT_TO_OBJECT_HEADER(Object);
    return Header->PointerCount;
}

static VOID PoolsTest(VOID)
{
    PVOID Ptr;
    ULONG AllocSize, i, AllocNumber;
    PVOID *Allocs;

    // Stress-test nonpaged pool
    for (i=1; i<10000; i++)
    {
        // make up some increasing, a bit irregular size
        AllocSize = i*10;

        if (i % 10)
            AllocSize++;

        if (i % 25)
            AllocSize += 13;

        // start with non-paged pool
        Ptr = ExAllocatePoolWithTag(NonPagedPool, AllocSize, TAG_POOLTEST);

        // it may fail due to no-memory condition
        if (!Ptr) break;

        // try to fully fill it
        RtlFillMemory(Ptr, AllocSize, 0xAB);

        // free it
        ExFreePoolWithTag(Ptr, TAG_POOLTEST);
    }

    // now paged one
    for (i=1; i<10000; i++)
    {
        // make up some increasing, a bit irregular size
        AllocSize = i*50;

        if (i % 10)
            AllocSize++;

        if (i % 25)
            AllocSize += 13;

        // start with non-paged pool
        Ptr = ExAllocatePoolWithTag(PagedPool, AllocSize, TAG_POOLTEST);

        // it may fail due to no-memory condition
        if (!Ptr) break;

        // try to fully fill it
        RtlFillMemory(Ptr, AllocSize, 0xAB);

        // free it
        ExFreePoolWithTag(Ptr, TAG_POOLTEST);
    }

    // test super-big allocations
    /*AllocSize = 2UL * 1024 * 1024 * 1024;
    Ptr = ExAllocatePoolWithTag(NonPagedPool, AllocSize, TAG_POOLTEST);
    ok(Ptr == NULL, "Allocating 2Gb of nonpaged pool should fail\n");

    Ptr = ExAllocatePoolWithTag(PagedPool, AllocSize, TAG_POOLTEST);
    ok(Ptr == NULL, "Allocating 2Gb of paged pool should fail\n");*/

    // now test allocating lots of small/medium blocks
    AllocNumber = 100000;
    Allocs = ExAllocatePoolWithTag(PagedPool, sizeof(*Allocs) * AllocNumber, TAG_POOLTEST);

    // alloc blocks
    for (i=0; i<AllocNumber; i++)
    {
        AllocSize = 42;
        Allocs[i] = ExAllocatePoolWithTag(NonPagedPool, AllocSize, TAG_POOLTEST);
    }

    // now free them
    for (i=0; i<AllocNumber; i++)
    {
        ExFreePoolWithTag(Allocs[i], TAG_POOLTEST);
    }


    ExFreePoolWithTag(Allocs, TAG_POOLTEST);
}

static
VOID
TestPoolTags(VOID)
{
    PVOID Memory;

    Memory = ExAllocatePoolWithTag(PagedPool, 8, 'MyTa');
    ok_eq_tag(KmtGetPoolTag(Memory), 'MyTa');
    ExFreePoolWithTag(Memory, 'MyTa');

    Memory = ExAllocatePoolWithTag(PagedPool, PAGE_SIZE, 'MyTa');
    ok_eq_tag(KmtGetPoolTag(Memory), 'TooL');
    ExFreePoolWithTag(Memory, 'MyTa');

    Memory = ExAllocatePoolWithTag(PagedPool, PAGE_SIZE - 3 * sizeof(PVOID), 'MyTa');
    ok_eq_tag(KmtGetPoolTag(Memory), 'TooL');
    ExFreePoolWithTag(Memory, 'MyTa');

    Memory = ExAllocatePoolWithTag(PagedPool, PAGE_SIZE - 4 * sizeof(PVOID) + 1, 'MyTa');
    ok_eq_tag(KmtGetPoolTag(Memory), 'TooL');
    ExFreePoolWithTag(Memory, 'MyTa');

    Memory = ExAllocatePoolWithTag(PagedPool, PAGE_SIZE - 4 * sizeof(PVOID), 'MyTa');
    ok_eq_tag(KmtGetPoolTag(Memory), 'MyTa');
    ExFreePoolWithTag(Memory, 'MyTa');
}

static
VOID
TestPoolQuota(VOID)
{
    PEPROCESS Process = PsGetCurrentProcess();
    PVOID Memory;
    LONG InitialRefCount;
    LONG RefCount;
    USHORT PoolType;

    InitialRefCount = GetRefCount(Process);

    /* We get some memory from this function, and it's properly aligned.
     * Also, it takes a reference to the process, and releases it on free */
    Memory = ExAllocatePoolWithQuotaTag(PagedPool | POOL_QUOTA_FAIL_INSTEAD_OF_RAISE,
                                        sizeof(LIST_ENTRY),
                                        'tQmK');
    ok(Memory != NULL, "ExAllocatePoolWithQuotaTag returned NULL\n");
    if (!skip(Memory != NULL, "No memory\n"))
    {
        ok((ULONG_PTR)Memory % sizeof(LIST_ENTRY) == 0,
           "Allocation %p is badly aligned\n",
           Memory);
        RefCount = GetRefCount(Process);
        ok_eq_long(RefCount, InitialRefCount + 1);

#ifdef _M_IX86
        if (GetNTVersion() <= _WIN32_WINNT_WIN7)
        {
            /* For x86 NT 6.2 and older: a pointer to the process is found right before the next pool header */
            PEPROCESS StoredProcess = ((PVOID *)((ULONG_PTR)Memory + 2 * sizeof(LIST_ENTRY)))[-1];
            ok_eq_pointer(StoredProcess, Process);
        }
#endif

        /* Pool type should have QUOTA_POOL_MASK set */
        PoolType = KmtGetPoolType(Memory);
        ok(PoolType != 0, "PoolType is 0\n");
        PoolType--;
        ok(PoolType & QUOTA_POOL_MASK, "PoolType = %x\n", PoolType);
        ok((PoolType & BASE_POOL_TYPE_MASK) == PagedPool ||                // Win2k3
           (PoolType & BASE_POOL_TYPE_MASK) == NonPagedPoolMustSucceed,    // Vista+ promotes the memory allocation
           "PoolType = %x\n", PoolType);

        ExFreePoolWithTag(Memory, 'tQmK');
        RefCount = GetRefCount(Process);
        ok_eq_long(RefCount, InitialRefCount);
    }

    /* Large allocations are page-aligned, don't reference the process */
    Memory = ExAllocatePoolWithQuotaTag(PagedPool | POOL_QUOTA_FAIL_INSTEAD_OF_RAISE,
                                        PAGE_SIZE,
                                        'tQmK');
    ok(Memory != NULL, "ExAllocatePoolWithQuotaTag returned NULL\n");
    if (!skip(Memory != NULL, "No memory\n"))
    {
        ok((ULONG_PTR)Memory % PAGE_SIZE == 0,
           "Allocation %p is badly aligned\n",
           Memory);
        RefCount = GetRefCount(Process);
        ok_eq_long(RefCount, InitialRefCount);
        ExFreePoolWithTag(Memory, 'tQmK');
        RefCount = GetRefCount(Process);
        ok_eq_long(RefCount, InitialRefCount);
    }

#ifdef _WIN64
    KmtStartSeh()
        Memory = ExAllocatePoolWithQuotaTag(PagedPool,
                                            0x7FFFFFFF,
                                            'tQmK');
        ok(Memory != NULL, "Failed to get 2GB block: %p\n", Memory);
        if (Memory)
            ExFreePoolWithTag(Memory, 'tQmK');
    KmtEndSeh(STATUS_SUCCESS);
#else
    /* Function raises by default */
    KmtStartSeh()
        Memory = ExAllocatePoolWithQuotaTag(PagedPool,
                                            0x7FFFFFFF,
                                            'tQmK');
        if (Memory)
            ExFreePoolWithTag(Memory, 'tQmK');
    KmtEndSeh(STATUS_INSUFFICIENT_RESOURCES);

    /* Function returns NULL with POOL_QUOTA_FAIL_INSTEAD_OF_RAISE */
    KmtStartSeh()
        Memory = ExAllocatePoolWithQuotaTag(PagedPool | POOL_QUOTA_FAIL_INSTEAD_OF_RAISE,
                                            0x7FFFFFFF,
                                            'tQmK');
        ok(Memory == NULL, "Successfully got 2GB block: %p\n", Memory);
        if (Memory)
            ExFreePoolWithTag(Memory, 'tQmK');
    KmtEndSeh(STATUS_SUCCESS);
#endif // _WIN64
}

static
VOID
TestBigPoolExpansion(VOID)
{
    POOL_TYPE PoolType;
    PVOID *BigAllocations;
    const ULONG MaxAllocations = 1024 * 128;
    ULONG NumAllocations;

    for (PoolType = NonPagedPool; PoolType <= PagedPool; PoolType++)
    {
        BigAllocations = ExAllocatePoolWithTag(PoolType,
                                               MaxAllocations * sizeof(*BigAllocations),
                                               'ABmK');

        /* Allocate a lot of pages (== big pool allocations) */
        for (NumAllocations = 0; NumAllocations < MaxAllocations; NumAllocations++)
        {
            BigAllocations[NumAllocations] = ExAllocatePoolWithTag(PoolType,
                                                                   PAGE_SIZE,
                                                                   'aPmK');
            if (BigAllocations[NumAllocations] == NULL)
            {
                NumAllocations--;
                break;
            }
        }

        trace("Got %lu allocations for PoolType %d\n", NumAllocations, PoolType);

        /* Free them */
        for (; NumAllocations < MaxAllocations; NumAllocations--)
        {
            ASSERT(BigAllocations[NumAllocations] != NULL);
            ExFreePoolWithTag(BigAllocations[NumAllocations],
                              'aPmK');
        }
        ExFreePoolWithTag(BigAllocations, 'ABmK');
    }
}

static
VOID
TestCacheAligned(VOID)
{
    static const POOL_TYPE PoolTypes[] =
    {
        NonPagedPoolCacheAligned, PagedPoolCacheAligned, NonPagedPoolNxCacheAligned
    };
    static const SIZE_T Sizes[] = { 1, 8, 24, 56, 64, 100, 129, 500, 1024, 2000, 3500 };
    PVOID Blocks[RTL_NUMBER_OF(Sizes)][8];
    PEPROCESS Process = PsGetCurrentProcess();
    LONG InitialRefCount;
    ULONG LineSize = KeGetRecommendedSharedDataAlignment();
    ULONG Type, Size, i, Round;
    PUCHAR Block;

    for (Type = 0; Type < RTL_NUMBER_OF(PoolTypes); Type++)
    {
        for (Round = 0; Round < 50; Round++)
        {
            for (i = 0; i < RTL_NUMBER_OF(Blocks[0]); i++)
            {
                for (Size = 0; Size < RTL_NUMBER_OF(Sizes); Size++)
                {
                    Block = ExAllocatePoolWithTag(PoolTypes[Type], Sizes[Size], 'aCmK');
                    Blocks[Size][i] = Block;
                    ok(Block != NULL, "No memory\n");
                    if (!Block)
                        continue;

                    ok(((ULONG_PTR)Block & (LineSize - 1)) == 0,
                       "Type 0x%x size %Iu: %p is not aligned\n",
                       PoolTypes[Type], Sizes[Size], Block);
                    ok_eq_tag(KmtGetPoolTag(Block), 'aCmK');
                    RtlFillMemory(Block, Sizes[Size], (UCHAR)(Size * 8 + i));
                }
            }

            /* Nobody may have written into the block of someone else */
            for (Size = 0; Size < RTL_NUMBER_OF(Sizes); Size++)
            {
                for (i = 0; i < RTL_NUMBER_OF(Blocks[0]); i++)
                {
                    Block = Blocks[Size][i];
                    if (!Block)
                        continue;

                    ok((Block[0] == (UCHAR)(Size * 8 + i)) &&
                       (Block[Sizes[Size] - 1] == (UCHAR)(Size * 8 + i)),
                       "Block %p of size %Iu was overwritten\n", Block, Sizes[Size]);
                    ExFreePoolWithTag(Block, 'aCmK');
                }
            }
        }

        /* The quota has to come back too */
        InitialRefCount = GetRefCount(Process);
        Block = ExAllocatePoolWithQuotaTag(PoolTypes[Type] | POOL_QUOTA_FAIL_INSTEAD_OF_RAISE,
                                           100,
                                           'aCmK');
        ok(Block != NULL, "No memory\n");
        if (Block)
        {
            ok(((ULONG_PTR)Block & (LineSize - 1)) == 0, "%p is not aligned\n", Block);
            RtlFillMemory(Block, 100, 0xAB);
            ok_eq_long(GetRefCount(Process), InitialRefCount + 1);
            ExFreePoolWithTag(Block, 'aCmK');
            ok_eq_long(GetRefCount(Process), InitialRefCount);
        }
    }
}

#ifdef _M_AMD64
static
BOOLEAN
IsExecutable(
    _In_ PVOID Address)
{
    /* The no-execute bit is the topmost one of the PTE */
    LONG64 *Pte = (PVOID)(0xFFFFF68000000000ULL + (((ULONG64)Address >> 9) & 0x7FFFFFFFF8ULL));
    return *Pte >= 0;
}

static
VOID
TestNoExecute(VOID)
{
    static const SIZE_T Sizes[] = { 16, 200, 2000, PAGE_SIZE, 3 * PAGE_SIZE };
    PVOID Nx, Normal;
    ULONG i, Round;

    for (Round = 0; Round < 200; Round++)
    {
        for (i = 0; i < RTL_NUMBER_OF(Sizes); i++)
        {
            Nx = ExAllocatePoolWithTag((Round & 1) ? NonPagedPoolNx : NonPagedPoolNxCacheAligned,
                                       Sizes[i],
                                       'xNmK');
            Normal = ExAllocatePoolWithTag(NonPagedPool, Sizes[i], 'xNmK');
            ok(Nx && Normal, "No memory\n");
            if (Nx)
                ok(!IsExecutable(Nx), "Size %Iu: %p is executable\n", Sizes[i], Nx);
            if (Normal)
            {
                ok(IsExecutable(Normal), "Size %Iu: %p is not executable\n", Sizes[i], Normal);

                /* This would crash with the wrong protection or a stale TLB */
                *(PUCHAR)Normal = 0xC3;
                ((VOID (*)(VOID))Normal)();
                ExFreePoolWithTag(Normal, 'xNmK');
            }
            if (Nx)
                ExFreePoolWithTag(Nx, 'xNmK');
        }
    }
}
#endif

START_TEST(ExPools)
{
    TestCacheAligned();
#ifdef _M_AMD64
    TestNoExecute();
#endif
    PoolsTest();
    TestPoolTags();
    TestPoolQuota();
    TestBigPoolExpansion();
}

/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Support routines for flushing the TLB
 * COPYRIGHT:   Copyright 2025 Timo Kreuzer <timo.kreuzer@reactos.org>
 */

/* INCLUDES *******************************************************************/

#include <ntoskrnl.h>

/* GLOBALS ********************************************************************/

volatile LONG KiTbFlushTimeStamp;

/* FUNCTIONS ******************************************************************/

#ifdef CONFIG_SMP
/**
 * @brief
 * Picks the processors that need a TB flush. The barrier orders the caller's
 * PTE writes before the read of the processor set.
 **/
static
KAFFINITY
KiGetTbFlushTargetSet(
    _In_ BOOLEAN AllProcessors)
{
    KeMemoryBarrier();

    if (AllProcessors)
        return KeActiveProcessors;

    return KeGetCurrentThread()->ApcState.Process->ActiveProcessors;
}

static
VOID
NTAPI
KiFlushSingleTbIpiWorker(
    _In_ PKIPI_CONTEXT PacketContext,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Parameter3)
{
    KxFlushSingleCurrentTb(Parameter1);
    KiIpiSignalPacketDone(PacketContext);
}
#endif

VOID
NTAPI
KeFlushSingleTb(
    _In_ PVOID Address,
    _In_ BOOLEAN AllProcessors)
{
#ifdef CONFIG_SMP
    KiIpiSendRequest(KiGetTbFlushTargetSet(AllProcessors),
                     KiFlushSingleTbIpiWorker,
                     Address,
                     NULL,
                     NULL);
#else
    KxFlushSingleCurrentTb(Address);
#endif
}

#ifdef CONFIG_SMP
static
VOID
NTAPI
KiFlushRangeTbIpiWorker(
    _In_ PKIPI_CONTEXT PacketContext,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Parameter3)
{
    KxFlushRangeCurrentTb(Parameter1, PtrToUlong(Parameter2));
    KiIpiSignalPacketDone(PacketContext);
}
#endif

VOID
NTAPI
KeFlushRangeTb(
    _In_ PVOID Address,
    _In_ ULONG NumberOfPages,
    _In_ BOOLEAN Global)
{
    /* If Global is true it means all TLB entries on all processors,
       otherwise non-global TLB entries on the process's active processors. */
    if (Global)
    {
        if (NumberOfPages > KxFlushIndividualGlobalPagesMaximum)
        {
            /* Flush the entire TLB instead */
            KeFlushEntireTb(TRUE, TRUE);
            return;
        }
    }
    else
    {
        if (NumberOfPages > KxFlushIndividualProcessPagesMaximum)
        {
            /* Flush the entire TLB instead */
            KeFlushProcessTb();
            return;
        }
    }

#ifdef CONFIG_SMP
    KiIpiSendRequest(KiGetTbFlushTargetSet(Global),
                     KiFlushRangeTbIpiWorker,
                     Address,
                     ULongToPtr(NumberOfPages),
                     NULL);
#else
    KxFlushRangeCurrentTb(Address, NumberOfPages);
#endif
}

#ifdef CONFIG_SMP
static
VOID
NTAPI
KiFlushProcessTbIpiWorker(
    _In_ PKIPI_CONTEXT PacketContext,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Parameter3)
{
    KxFlushProcessCurrentTb();
    KiIpiSignalPacketDone(PacketContext);
}
#endif

VOID
NTAPI
KeFlushProcessTb(VOID)
{
#ifdef CONFIG_SMP
    KiIpiSendRequest(KiGetTbFlushTargetSet(FALSE),
                     KiFlushProcessTbIpiWorker,
                     NULL,
                     NULL,
                     NULL);
#else
    KxFlushProcessCurrentTb();
#endif
}

#ifdef CONFIG_SMP
static
VOID
NTAPI
KiFlushEntireTbIpiWorker(
    _In_ PKIPI_CONTEXT PacketContext,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Parameter3)
{
    /* Flush the current TB */
    KxFlushEntireCurrentTb();
    KiIpiSignalPacketDone(PacketContext);
}
#endif

VOID
NTAPI
KeFlushEntireTb(
    _In_ BOOLEAN Invalid,
    _In_ BOOLEAN AllProcessors)
{
#ifdef CONFIG_SMP
    KiIpiSendRequest(KiGetTbFlushTargetSet(AllProcessors),
                     KiFlushEntireTbIpiWorker,
                     NULL,
                     NULL,
                     NULL);
#else
    KxFlushEntireCurrentTb();
#endif

    InterlockedIncrement(&KiTbFlushTimeStamp);
}

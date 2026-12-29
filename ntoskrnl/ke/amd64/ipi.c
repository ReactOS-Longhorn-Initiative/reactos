/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     IPI code for x64
 * COPYRIGHT:   Copyright 2023 Timo Kreuzer <timo.kreuzer@reactos.org>
 */

/* INCLUDES *******************************************************************/

#include <ntoskrnl.h>
#define NDEBUG
#include <debug.h>

/* GLOBALS ********************************************************************/

extern KSPIN_LOCK KiReverseStallIpiLock;

/* PRIVATE FUNCTIONS **********************************************************/

VOID
KiIpiInterruptHandler(VOID)
{
    PKPRCB Prcb = KeGetCurrentPrcb();
    KREQUEST_PACKET RequestPacket;
    PKIPI_WORKER WorkerRoutine;
    ULONG SenderIndex;

    /* Process all request packets */
    while (BitScanForwardAffinity(&SenderIndex,
                                  ReadULong64NoFence(&Prcb->SenderSummary)))
    {
        ASSERT(SenderIndex < (ULONG)KeNumberProcessors);

        /* Take the packet out of the mailbox before freeing the slot */
        RequestPacket = Prcb->RequestMailbox[SenderIndex].RequestPacket;
        InterlockedAnd64((PLONG64)&Prcb->SenderSummary,
                         ~AFFINITY_MASK(SenderIndex));

        /* The worker is responsible for signaling the packet done */
        WorkerRoutine = (PKIPI_WORKER)RequestPacket.WorkerRoutine;
        WorkerRoutine((PKIPI_CONTEXT)KiProcessorBlock[SenderIndex],
                      RequestPacket.CurrentPacket[0],
                      RequestPacket.CurrentPacket[1],
                      RequestPacket.CurrentPacket[2]);
    }
}

VOID
FASTCALL
KiIpiSignalPacketDone(
    _In_opt_ PKIPI_CONTEXT PacketContext)
{
    PKPRCB SenderPrcb = (PKPRCB)PacketContext;

    /* Worker was called locally, there is no sender to report to */
    if (SenderPrcb == NULL)
        return;

    InterlockedAnd64((PLONG64)&SenderPrcb->TargetSet,
                     ~KeGetCurrentPrcb()->SetMember);
}

/**
 * @brief
 * Posts a packet to every remote target and sends the IPI. The caller must hold
 * KiReverseStallIpiLock at SYNCH_LEVEL.
 **/
static
VOID
KiIpiPublishPacket(
    _In_ KAFFINITY RemoteSet,
    _In_ PKREQUEST_PACKET RequestPacket)
{
    PKPRCB Prcb = KeGetCurrentPrcb();
    PKPRCB TargetPrcb;
    KAFFINITY RemainingSet;
    ULONG Processor;

    /* HalRequestIpi would broadcast an empty set if only one CPU is active */
    ASSERT(RemoteSet != 0);
    ASSERT((RemoteSet & Prcb->SetMember) == 0);
    ASSERT(Prcb->TargetSet == 0);

    Prcb->TargetSet = RemoteSet;

    RemainingSet = RemoteSet;
    while (RemainingSet != 0)
    {
        NT_VERIFY(BitScanForwardAffinity(&Processor, RemainingSet) != FALSE);
        ASSERT(Processor < (ULONG)KeNumberProcessors);
        RemainingSet &= ~AFFINITY_MASK(Processor);

        /* TODO: Pick a free slot instead, to support more than 64 CPUs */
        TargetPrcb = KiProcessorBlock[Processor];
        ASSERT((TargetPrcb->SenderSummary & Prcb->SetMember) == 0);
        TargetPrcb->RequestMailbox[Prcb->Number].RequestPacket = *RequestPacket;

        /* The target may read the packet as soon as it sees this bit */
        InterlockedOr64((PLONG64)&TargetPrcb->SenderSummary, Prcb->SetMember);
    }

    HalRequestIpi(RemoteSet);
}

static
VOID
KiIpiWaitForTargets(VOID)
{
    PKPRCB Prcb = KeGetCurrentPrcb();

    while (ReadULong64NoFence(&Prcb->TargetSet) != 0)
    {
        YieldProcessor();
        KeMemoryBarrier();
    }
}

static
VOID
NTAPI
KiIpiGenericCallTarget(
    _In_opt_ PKIPI_CONTEXT PacketContext,
    _In_ PVOID BroadcastFunction,
    _In_opt_ PVOID Argument,
    _In_ PVOID Count)
{
    PKIPI_BROADCAST_WORKER Worker = (PKIPI_BROADCAST_WORKER)BroadcastFunction;

    /* Check in and wait for every processor so the function runs everywhere at once */
    InterlockedDecrementUL((PULONG)Count);
    while (*(volatile ULONG *)Count != 0)
    {
        YieldProcessor();
        KeMemoryBarrier();
    }

    Worker((ULONG_PTR)Argument);
    KiIpiSignalPacketDone(PacketContext);
}

VOID
NTAPI
KiIpiSendRequest(
    _In_ KAFFINITY TargetSet,
    _In_ PKIPI_WORKER WorkerRoutine,
    _In_opt_ PVOID Parameter1,
    _In_opt_ PVOID Parameter2,
    _In_opt_ PVOID Parameter3)
{
    KREQUEST_PACKET RequestPacket;
    KAFFINITY SetMember, RemoteSet;
    KIRQL OldIrql;

    /* Raise first so the thread cannot migrate away from this PRCB */
    KeRaiseIrql(SYNCH_LEVEL, &OldIrql);
    SetMember = KeGetCurrentPrcb()->SetMember;

    TargetSet &= KeActiveProcessors;
    RemoteSet = TargetSet & ~SetMember;

    if (RemoteSet != 0)
    {
        RequestPacket.WorkerRoutine = (PVOID)WorkerRoutine;
        RequestPacket.CurrentPacket[0] = Parameter1;
        RequestPacket.CurrentPacket[1] = Parameter2;
        RequestPacket.CurrentPacket[2] = Parameter3;

        KeAcquireSpinLockAtDpcLevel(&KiReverseStallIpiLock);
        KiIpiPublishPacket(RemoteSet, &RequestPacket);
    }

    /* Run on the current processor, if requested */
    if (TargetSet & SetMember)
        WorkerRoutine(NULL, Parameter1, Parameter2, Parameter3);

    if (RemoteSet != 0)
    {
        /* Do not return until every target has finished */
        KiIpiWaitForTargets();
        KeReleaseSpinLockFromDpcLevel(&KiReverseStallIpiLock);
    }

    KeLowerIrql(OldIrql);
}

VOID
FASTCALL
KiIpiSend(
    _In_ KAFFINITY TargetSet,
    _In_ ULONG IpiRequest)
{
    /* Check if we can send the IPI directly */
    if (IpiRequest == IPI_APC)
    {
        HalSendSoftwareInterrupt(TargetSet, APC_LEVEL);
    }
    else if (IpiRequest == IPI_DPC)
    {
        HalSendSoftwareInterrupt(TargetSet, DISPATCH_LEVEL);
    }
    else if (IpiRequest == IPI_FREEZE)
    {
        /* On x64 the freeze IPI is an NMI */
        HalSendNMI(TargetSet);
    }
    else
    {
        __debugbreak();
    }
}

/* PUBLIC FUNCTIONS ***********************************************************/

ULONG_PTR
NTAPI
KeIpiGenericCall(
    _In_ PKIPI_BROADCAST_WORKER BroadcastFunction,
    _In_ ULONG_PTR Argument)
{
    KREQUEST_PACKET RequestPacket;
    KAFFINITY RemoteSet, RemainingSet;
    KIRQL OldIrql, SynchIrql;
    ULONG_PTR Status;
    volatile ULONG Count;

    /* Raise to synchronization level if required */
    OldIrql = KeGetCurrentIrql();
    if (OldIrql < SYNCH_LEVEL)
        KeRaiseIrql(SYNCH_LEVEL, &OldIrql);

    KeAcquireSpinLockAtDpcLevel(&KiReverseStallIpiLock);

    RemoteSet = KeActiveProcessors & ~KeGetCurrentPrcb()->SetMember;
    if (RemoteSet != 0)
    {
        /* Count the targets from the set itself, so both always agree */
        Count = 1;
        for (RemainingSet = RemoteSet; RemainingSet != 0; RemainingSet &= RemainingSet - 1)
            Count++;

        RequestPacket.WorkerRoutine = (PVOID)KiIpiGenericCallTarget;
        RequestPacket.CurrentPacket[0] = (PVOID)BroadcastFunction;
        RequestPacket.CurrentPacket[1] = (PVOID)Argument;
        RequestPacket.CurrentPacket[2] = (PVOID)&Count;
        KiIpiPublishPacket(RemoteSet, &RequestPacket);

        /* Spin until the other processors are ready */
        while (Count != 1)
        {
            YieldProcessor();
            KeMemoryBarrier();
        }
    }

    KeRaiseIrql(IPI_LEVEL, &SynchIrql);

    /* Let the other processors know it is time */
    Count = 0;

    Status = BroadcastFunction(Argument);

    if (RemoteSet != 0)
        KiIpiWaitForTargets();

    /* Drop back to the previous level before releasing the lock */
    KeLowerIrql(SynchIrql);
    KeReleaseSpinLockFromDpcLevel(&KiReverseStallIpiLock);
    KeLowerIrql(OldIrql);
    return Status;
}

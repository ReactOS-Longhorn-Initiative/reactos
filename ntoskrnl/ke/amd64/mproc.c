/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Architecture specific source file to hold multiprocessor functions
 * COPYRIGHT:   Copyright 2023 Justin Miller <justin.miller@reactos.org>
 */

/* INCLUDES *****************************************************************/

#include <ntoskrnl.h>

#define NDEBUG
#include <debug.h>

typedef struct _APINFO
{
    DECLSPEC_ALIGN(PAGE_SIZE) KIDTENTRY64 Idt[256];
    DECLSPEC_ALIGN(PAGE_SIZE) KGDTENTRY64 Gdt[128];
    KIPCR Pcr;
    ETHREAD Thread;
    KTSS64 Tss;
} APINFO, *PAPINFO;

VOID
NTAPI
KiSaveProcessorControlState(OUT PKPROCESSOR_STATE ProcessorState);

/* FUNCTIONS *****************************************************************/

CODE_SEG("INIT")
VOID
NTAPI
KeStartAllProcessors(VOID)
{
    PVOID KernelStack = NULL, DpcStack = NULL;
    PVOID DoubleFaultStack = NULL, NmiStack = NULL;
    ULONG ProcessorCount;
    ULONG MaximumProcessors;
    PAPINFO APInfo = NULL;
    PKPROCESSOR_STATE ProcessorState;

    /* Honor the run-time and boot-time processor limits */
    MaximumProcessors = KeMaximumProcessors;
    if (KeNumprocSpecified)
        MaximumProcessors = min(MaximumProcessors, KeNumprocSpecified);
    if (KeBootprocSpecified)
        MaximumProcessors = min(MaximumProcessors, KeBootprocSpecified);

    /* Start at 1 because the boot CPU is already running */
    for (ProcessorCount = 1; ProcessorCount < MaximumProcessors; ProcessorCount++)
    {
        /* Allocate structures for a new CPU. */
        APInfo = ExAllocatePoolZero(NonPagedPool, sizeof(*APInfo), TAG_KERNEL);
        if (APInfo == NULL)
        {
            DPRINT1("Failed to allocate APInfo\n");
            break;
        }
        ASSERT(ALIGN_DOWN_POINTER_BY(APInfo, PAGE_SIZE) == APInfo);

        /* Allocate a kernel stack */
        KernelStack = MmCreateKernelStack(FALSE, 0);
        if (KernelStack == NULL)
        {
            DPRINT1("Failed to allocate kernel stack\n");
            break;
        }

        /* Allocate a DPC stack */
        DpcStack = MmCreateKernelStack(FALSE, 0);
        if (DpcStack == NULL)
        {
            DPRINT1("Failed to allocate DPC stack\n");
            break;
        }

        /* Allocate a double-fault stack */
        DoubleFaultStack = MmCreateKernelStack(FALSE, 0);
        if (DoubleFaultStack == NULL)
        {
            DPRINT1("Failed to allocate double-fault stack\n");
            break;
        }

        /* Allocate an NMI stack */
        NmiStack = MmCreateKernelStack(FALSE, 0);
        if (NmiStack == NULL)
        {
            DPRINT1("Failed to allocate NMI stack\n");
            break;
        }

        /* Copy the GDT and IDT */
        PKIPCR CurrentPcr = (PKIPCR)KeGetPcr();
        RtlCopyMemory(APInfo->Gdt, CurrentPcr->GdtBase, sizeof(APInfo->Gdt));
        RtlCopyMemory(APInfo->Idt, CurrentPcr->IdtBase, sizeof(APInfo->Idt));

        /* Initialize PCR and TSS */
        KiInitializeProcessorBootStructures(ProcessorCount,
                                            &APInfo->Pcr,
                                            APInfo->Gdt,
                                            APInfo->Idt,
                                            &APInfo->Tss,
                                            &APInfo->Thread.Tcb,
                                            KernelStack,
                                            DpcStack,
                                            DoubleFaultStack,
                                            NmiStack);

        /* Set up the processor state */
        ProcessorState = &APInfo->Pcr.Prcb.ProcessorState;
        KiSaveProcessorControlState(ProcessorState);

        /* Set up GDT and IDT in the ProcessorState */
        ProcessorState->SpecialRegisters.Gdtr.Base = APInfo->Gdt;
        ProcessorState->SpecialRegisters.Gdtr.Limit = sizeof(APInfo->Gdt) - 1;
        ProcessorState->SpecialRegisters.Idtr.Base = APInfo->Idt;
        ProcessorState->SpecialRegisters.Idtr.Limit = sizeof(APInfo->Idt) - 1;

        /* Set up parameters for entry point */
        ProcessorState->ContextFrame.Rsp = (ULONG64)KernelStack - 5 * 8;
        ProcessorState->ContextFrame.Rip = (ULONG64)KiSystemStartup;
        ProcessorState->ContextFrame.Rcx = (ULONG64)KeLoaderBlock;

        /* Set up the loader-block */
        KeLoaderBlock->KernelStack = (ULONG64)KernelStack;
        KeLoaderBlock->Thread = (ULONG64)&APInfo->Thread;
        KeLoaderBlock->Process = (ULONG64)PsIdleProcess;
        KeLoaderBlock->Prcb = (ULONG64)&APInfo->Pcr.Prcb;

        /* Start the next processor */
        DPRINT1("Attempting to start processor #%u\n", ProcessorCount);
        if (!HalStartNextProcessor(KeLoaderBlock, ProcessorState))
        {
            DPRINT1("Failed to start processor #%u\n", ProcessorCount);
            break;
        }

        /* Wait for it to start */
        while (KeLoaderBlock->Prcb)
        {
            //TODO: Add a time out so we don't wait forever
            KeMemoryBarrier();
            YieldProcessor();
        }

        /* The running processor owns these now */
        APInfo = NULL;
        KernelStack = NULL;
        DpcStack = NULL;
        DoubleFaultStack = NULL;
        NmiStack = NULL;
    }

    if (KernelStack != NULL)
    {
        MmDeleteKernelStack(KernelStack, FALSE);
    }

    if (DpcStack != NULL)
    {
        MmDeleteKernelStack(DpcStack, FALSE);
    }

    if (DoubleFaultStack != NULL)
    {
        MmDeleteKernelStack(DoubleFaultStack, FALSE);
    }

    if (NmiStack != NULL)
    {
        MmDeleteKernelStack(NmiStack, FALSE);
    }

    if (APInfo != NULL)
    {
        ExFreePoolWithTag(APInfo, TAG_KERNEL);
    }
}

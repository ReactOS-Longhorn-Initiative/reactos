/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Maps the older KD transport calls to the Windows 10 KD DLL exports
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

/* INCLUDES ******************************************************************/

#include <ntoskrnl.h>
#define NDEBUG
#include <debug.h>

/* FUNCTIONS *****************************************************************/

#if (DLL_EXPORT_VERSION >= 0xA00)

NTSTATUS
NTAPI
KdDebuggerInitialize0(
    _In_opt_ PLOADER_PARAMETER_BLOCK LoaderBlock)
{
    return KdInitialize(0, LoaderBlock, &KdpContext);
}

NTSTATUS
NTAPI
KdDebuggerInitialize1(
    _In_opt_ PLOADER_PARAMETER_BLOCK LoaderBlock)
{
    return KdInitialize(1, LoaderBlock, &KdpContext);
}

NTSTATUS
NTAPI
KdD0Transition(VOID)
{
    return KdPower(PowerDeviceD0, &KdpContext);
}

NTSTATUS
NTAPI
KdD3Transition(VOID)
{
    return KdPower(PowerDeviceD3, &KdpContext);
}

/* Windows 10 KD DLLs no longer save and restore the port state */
NTSTATUS
NTAPI
KdSave(
    _In_ BOOLEAN SleepTransition)
{
    UNREFERENCED_PARAMETER(SleepTransition);
    return STATUS_SUCCESS;
}

NTSTATUS
NTAPI
KdRestore(
    _In_ BOOLEAN SleepTransition)
{
    UNREFERENCED_PARAMETER(SleepTransition);
    return STATUS_SUCCESS;
}

#endif /* DLL_EXPORT_VERSION >= 0xA00 */

/* EOF */

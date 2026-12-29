/*
 * PROJECT:     ReactOS NT User-Mode Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Sends event tracing requests to the kernel
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "etw.h"

#define NDEBUG
#include <debug.h>

/* Stays open until the process ends */
static HANDLE TraceDevice;

/**
 * @brief Sets the last error, unless there is none, and returns it.
 */
ULONG
NTAPI
TraceSetError(
    _In_ ULONG Error)
{
    if (Error != ERROR_SUCCESS)
        RtlSetLastWin32Error(Error);

    return Error;
}

NTSTATUS
NTAPI
TraceOpenDevice(
    _Out_ PHANDLE Device)
{
    UNICODE_STRING DeviceName = RTL_CONSTANT_STRING(L"\\DosDevices\\WMIDataDevice");
    OBJECT_ATTRIBUTES ObjectAttributes;
    IO_STATUS_BLOCK IoStatus;
    HANDLE NewDevice;
    NTSTATUS Status;

    if (!TraceDevice)
    {
        InitializeObjectAttributes(&ObjectAttributes,
                                   &DeviceName,
                                   OBJ_CASE_INSENSITIVE,
                                   NULL,
                                   NULL);
        Status = NtOpenFile(&NewDevice,
                            GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE,
                            &ObjectAttributes,
                            &IoStatus,
                            FILE_SHARE_READ | FILE_SHARE_WRITE,
                            0);
        if (!NT_SUCCESS(Status))
            return Status;

        /* Another thread may have been faster */
        if (InterlockedCompareExchangePointer(&TraceDevice, NewDevice, NULL))
            NtClose(NewDevice);
    }

    *Device = TraceDevice;
    return STATUS_SUCCESS;
}

/**
 * @brief Sends a request to the kernel and waits for the answer.
 */
NTSTATUS
NTAPI
TraceSendRequest(
    _In_ ULONG IoControlCode,
    _In_reads_bytes_(InputSize) PVOID Input,
    _In_ ULONG InputSize,
    _Out_writes_bytes_(OutputSize) PVOID Output,
    _In_ ULONG OutputSize,
    _Out_opt_ PULONG ReturnSize)
{
    IO_STATUS_BLOCK IoStatus;
    HANDLE Device, Event;
    NTSTATUS Status;

    Status = TraceOpenDevice(&Device);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = NtCreateEvent(&Event, EVENT_ALL_ACCESS, NULL, NotificationEvent, FALSE);
    if (!NT_SUCCESS(Status))
        return Status;

    IoStatus.Information = 0;
    Status = NtDeviceIoControlFile(Device,
                                   Event,
                                   NULL,
                                   NULL,
                                   &IoStatus,
                                   IoControlCode,
                                   Input,
                                   InputSize,
                                   Output,
                                   OutputSize);
    if (Status == STATUS_PENDING)
    {
        NtWaitForSingleObject(Event, FALSE, NULL);
        Status = IoStatus.Status;
    }

    NtClose(Event);

    if (ReturnSize)
        *ReturnSize = NT_SUCCESS(Status) ? (ULONG)IoStatus.Information : 0;

    return Status;
}

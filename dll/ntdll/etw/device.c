/*
 * PROJECT:     ReactOS NT User-Mode Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Sends event tracing requests to the kernel
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "etw.h"
#include <stdio.h>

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

VOID
NTAPI
TraceMakeGuidName(
    _In_ LPCGUID Guid,
    _Out_writes_(TRACE_GUID_NAME_LENGTH) PWCHAR Buffer,
    _Out_ PUNICODE_STRING Name)
{
    _snwprintf(Buffer,
               TRACE_GUID_NAME_LENGTH,
               L"\\WmiGuid\\%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
               Guid->Data1, Guid->Data2, Guid->Data3,
               Guid->Data4[0], Guid->Data4[1], Guid->Data4[2], Guid->Data4[3],
               Guid->Data4[4], Guid->Data4[5], Guid->Data4[6], Guid->Data4[7]);
    RtlInitUnicodeString(Name, Buffer);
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

    do
    {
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
    } while (Status == STATUS_WMI_TRY_AGAIN);

    NtClose(Event);

    if (ReturnSize)
        *ReturnSize = NT_SUCCESS(Status) ? (ULONG)IoStatus.Information : 0;

    return Status;
}

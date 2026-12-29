/*
 * PROJECT:     ReactOS ACPI to WMI Mapping Driver
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Shared declarations
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <ntddk.h>
#include <ntintsafe.h>
#include <wdmguid.h>
#include <acpiioct.h>
#include <wmilib.h>
#include <wmistr.h>
#include <section_attribs.h>

#define TAG_WMIACPI 'AimW'

/* What the firmware says about a data block in _WDG */
#define MAPPING_FLAG_EXPENSIVE  0x01
#define MAPPING_FLAG_METHODS    0x02
#define MAPPING_FLAG_STRING     0x04
#define MAPPING_FLAG_EVENT      0x08

typedef struct _WMI_MAPPING
{
    GUID Guid;
    union
    {
        /* The last two letters of the control methods */
        UCHAR ObjectId[2];
        /* The value that ASL passes to Notify */
        UCHAR NotifyValue;
    };
    UCHAR InstanceCount;
    UCHAR Flags;
} WMI_MAPPING, *PWMI_MAPPING;

C_ASSERT(sizeof(WMI_MAPPING) == 20);

typedef struct _DEVICE_EXTENSION
{
    PDEVICE_OBJECT Self;
    PDEVICE_OBJECT PhysicalDevice;
    PDEVICE_OBJECT LowerDevice;
    IO_REMOVE_LOCK RemoveLock;

    /* The index of a mapping is also its index in the list of WMILIB */
    WMILIB_CONTEXT WmiLibContext;
    PWMI_MAPPING Mappings;
    BOOLEAN IsRegistered;

    /* Protects the fields below */
    KMUTEX NotifyMutex;
    ACPI_INTERFACE_STANDARD AcpiInterface;
    BOOLEAN HasInterface;
    BOOLEAN IsNotifyRegistered;
} DEVICE_EXTENSION, *PDEVICE_EXTENSION;

/* eval.c */

NTSTATUS
NTAPI
EvaluateMethod(
    _In_ PDEVICE_OBJECT PhysicalDevice,
    _In_reads_bytes_(InputSize) PVOID Input,
    _In_ ULONG InputSize,
    _Out_writes_bytes_to_opt_(*ResultSize, *ResultSize) PVOID Result,
    _Inout_ PULONG ResultSize);

NTSTATUS
NTAPI
EvaluateWithInteger(
    _In_ PDEVICE_OBJECT PhysicalDevice,
    _In_ ULONG MethodName,
    _In_ ULONG Integer,
    _Out_writes_bytes_to_opt_(*ResultSize, *ResultSize) PVOID Result,
    _Inout_ PULONG ResultSize);

NTSTATUS
NTAPI
EvaluateWithData(
    _In_ PDEVICE_OBJECT PhysicalDevice,
    _In_ ULONG MethodName,
    _In_reads_(IntegerCount) const ULONG *Integers,
    _In_ ULONG IntegerCount,
    _In_ BOOLEAN IsString,
    _In_reads_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize,
    _Out_writes_bytes_to_opt_(*ResultSize, *ResultSize) PVOID Result,
    _Inout_ PULONG ResultSize);

/* wmi.c */

extern UNICODE_STRING DriverRegistryPath;

VOID
NTAPI
InitializeWmiContext(
    _Out_ PWMILIB_CONTEXT Context);

VOID
NTAPI
StopNotifications(
    _In_ PDEVICE_EXTENSION Extension);

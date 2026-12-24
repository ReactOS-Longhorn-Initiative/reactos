/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Keeps track of the devices that provide WMI data
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#include "wmip.h"

#define NDEBUG
#include <debug.h>

/* A spin lock because drivers look up their provider ID at DISPATCH_LEVEL */
static KSPIN_LOCK ProviderListLock;
static LIST_ENTRY ProviderList = { &ProviderList, &ProviderList };

#ifdef _WIN64
static ULONG LastProviderId;
#endif

/**
 * @brief Finds the provider of a device. The caller must hold ProviderListLock.
 */
_Requires_lock_held_(ProviderListLock)
static
PWMIP_PROVIDER
WmipLookupProvider(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    PLIST_ENTRY Entry;

    for (Entry = ProviderList.Flink; Entry != &ProviderList; Entry = Entry->Flink)
    {
        Provider = CONTAINING_RECORD(Entry, WMIP_PROVIDER, ListEntry);
        if (Provider->DeviceObject == DeviceObject)
            return Provider;
    }

    return NULL;
}

/**
 * @brief Adds a device to the list and references it until WmipDetachProvider.
 *
 * Callback providers pass a function instead of a device, so there is nothing to reference.
 */
NTSTATUS
NTAPI
WmipAttachProvider(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_ BOOLEAN IsCallback)
{
    PWMIP_PROVIDER Provider;
    BOOLEAN IsKnown;
    KIRQL OldIrql;

    Provider = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Provider), TAG_WMI_PROVIDER);
    if (!Provider)
        return STATUS_INSUFFICIENT_RESOURCES;

    RtlZeroMemory(Provider, sizeof(*Provider));
    Provider->DeviceObject = DeviceObject;
    Provider->IsCallback = IsCallback;

    if (!IsCallback)
        ObReferenceObject(DeviceObject);

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    IsKnown = (WmipLookupProvider(DeviceObject) != NULL);
    if (!IsKnown)
    {
        /* 32-bit drivers use the device pointer as the ID */
#ifdef _WIN64
        Provider->ProviderId = ++LastProviderId;
#else
        Provider->ProviderId = (ULONG)DeviceObject;
#endif
        InsertTailList(&ProviderList, &Provider->ListEntry);
    }
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (!IsKnown)
        return STATUS_SUCCESS;

    if (!IsCallback)
        ObDereferenceObject(DeviceObject);

    ExFreePoolWithTag(Provider, TAG_WMI_PROVIDER);
    return STATUS_OBJECT_NAME_EXISTS;
}

NTSTATUS
NTAPI
WmipDetachProvider(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider = WmipLookupProvider(DeviceObject);
    if (Provider)
        RemoveEntryList(&Provider->ListEntry);
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    if (!Provider)
        return STATUS_INVALID_PARAMETER;

    if (!Provider->IsCallback)
        ObDereferenceObject(DeviceObject);

    ExFreePoolWithTag(Provider, TAG_WMI_PROVIDER);
    return STATUS_SUCCESS;
}

/**
 * @brief Marks a provider that is about to go away, it must not get new requests.
 */
NTSTATUS
NTAPI
WmipBlockProvider(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider = WmipLookupProvider(DeviceObject);
    if (Provider)
        Provider->IsBlocked = TRUE;
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return Provider ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

/**
 * @brief Handles a provider whose data blocks have changed.
 */
NTSTATUS
NTAPI
WmipUpdateProvider(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    KIRQL OldIrql;

    /* FIXME: Ask the driver for its new data blocks */
    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider = WmipLookupProvider(DeviceObject);
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return Provider ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

#ifdef _WIN64
/*
 * @implemented
 */
ULONG
NTAPI
IoWMIDeviceObjectToProviderId(
    _In_ PDEVICE_OBJECT DeviceObject)
{
    PWMIP_PROVIDER Provider;
    ULONG ProviderId = 0;
    KIRQL OldIrql;

    KeAcquireSpinLock(&ProviderListLock, &OldIrql);
    Provider = WmipLookupProvider(DeviceObject);
    if (Provider)
        ProviderId = Provider->ProviderId;
    KeReleaseSpinLock(&ProviderListLock, OldIrql);

    return ProviderId;
}
#endif

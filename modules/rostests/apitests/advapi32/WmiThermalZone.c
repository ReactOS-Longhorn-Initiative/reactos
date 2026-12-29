/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for the WMI data that the ACPI driver has for thermal zones
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <wmium.h>

/* MSAcpi_ThermalZoneTemperature */
static GUID TemperatureGuid =
    { 0xa1bc18c0, 0xa7c8, 0x11d1, { 0xbf, 0x3c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10 } };

/* All temperatures are in tenths of a Kelvin */
typedef struct _ZONE_TEMPERATURE
{
    ULONG ThermalStamp;
    ULONG ThermalConstant1;
    ULONG ThermalConstant2;
    ULONG Reserved;
    ULONG SamplingPeriod;
    ULONG CurrentTemperature;
    ULONG PassiveTripPoint;
    ULONG CriticalTripPoint;
    ULONG ActiveTripPointCount;
    ULONG ActiveTripPoint[10];
} ZONE_TEMPERATURE, *PZONE_TEMPERATURE;

static
void
Test_Zone(
    _In_ WMIHANDLE Block,
    _In_ PCWSTR Name,
    _In_ PZONE_TEMPERATURE Expected)
{
    ULONG64 Buffer[64];
    PWNODE_SINGLE_INSTANCE Instance = (PWNODE_SINGLE_INSTANCE)Buffer;
    ULONG Size = sizeof(Buffer);
    PZONE_TEMPERATURE Data;
    ULONG Error, i;

    trace("%S: %lu, passive %lu, critical %lu, %lu active\n",
          Name,
          Expected->CurrentTemperature,
          Expected->PassiveTripPoint,
          Expected->CriticalTripPoint,
          Expected->ActiveTripPointCount);

    ok(!_wcsnicmp(Name, L"ACPI\\ThermalZone\\", 17), "Unexpected name %S\n", Name);
    ok(Expected->CurrentTemperature != 0, "No temperature\n");
    ok(Expected->ActiveTripPointCount <= _countof(Expected->ActiveTripPoint),
       "ActiveTripPointCount = %lu\n", Expected->ActiveTripPointCount);

    /* The temperature may change at any time, but the trip points should not */
    Error = WmiQuerySingleInstanceW(Block, Name, &Size, Buffer);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;

    ok_long(Instance->SizeDataBlock, sizeof(*Data));
    Data = (PZONE_TEMPERATURE)((PUCHAR)Instance + Instance->DataBlockOffset);
    ok(Data->CurrentTemperature != 0, "No temperature\n");
    ok_long(Data->PassiveTripPoint, Expected->PassiveTripPoint);
    ok_long(Data->CriticalTripPoint, Expected->CriticalTripPoint);
    ok_long(Data->ActiveTripPointCount, Expected->ActiveTripPointCount);
    for (i = 0; i < min(Data->ActiveTripPointCount, _countof(Data->ActiveTripPoint)); i++)
        ok_long(Data->ActiveTripPoint[i], Expected->ActiveTripPoint[i]);
}

static
void
Test_AllZones(
    _In_ WMIHANDLE Block,
    _In_ PWNODE_ALL_DATA AllData)
{
    PZONE_TEMPERATURE Data;
    PULONG NameOffsets;
    WCHAR Name[MAX_PATH];
    ULONG Offset, Length, i;
    PUSHORT Counted;

    for (;;)
    {
        ok(IsEqualGUID(&AllData->WnodeHeader.Guid, &TemperatureGuid), "Wrong GUID\n");
        ok(AllData->InstanceCount != 0, "No instances\n");

        NameOffsets = (PULONG)((PUCHAR)AllData + AllData->OffsetInstanceNameOffsets);
        for (i = 0; i < AllData->InstanceCount; i++)
        {
            if (AllData->WnodeHeader.Flags & WNODE_FLAG_FIXED_INSTANCE_SIZE)
            {
                Offset = AllData->DataBlockOffset + i * AllData->FixedInstanceSize;
                Length = AllData->FixedInstanceSize;
            }
            else
            {
                Offset = AllData->OffsetInstanceDataAndLength[i].OffsetInstanceData;
                Length = AllData->OffsetInstanceDataAndLength[i].LengthInstanceData;
            }

            ok_long(Length, sizeof(*Data));
            if (Length != sizeof(*Data))
                continue;

            Data = (PZONE_TEMPERATURE)((PUCHAR)AllData + Offset);
            Counted = (PUSHORT)((PUCHAR)AllData + NameOffsets[i]);
            Length = min(*Counted / sizeof(WCHAR), _countof(Name) - 1);
            CopyMemory(Name, Counted + 1, Length * sizeof(WCHAR));
            Name[Length] = UNICODE_NULL;
            Test_Zone(Block, Name, Data);
        }

        if (!AllData->WnodeHeader.Linkage)
            break;
        AllData = (PWNODE_ALL_DATA)((PUCHAR)AllData + AllData->WnodeHeader.Linkage);
    }
}

START_TEST(WmiThermalZone)
{
    PWNODE_ALL_DATA AllData;
    ULONG Error, Size = 0;
    WMIHANDLE Block;

    Error = WmiOpenBlock(&TemperatureGuid, WMIGUID_QUERY, &Block);
    if (Error != ERROR_SUCCESS)
    {
        ok_long(Error, ERROR_WMI_GUID_NOT_FOUND);
        skip("No thermal zones\n");
        return;
    }

    Error = WmiQueryAllDataW(Block, &Size, NULL);
    ok_long(Error, ERROR_INSUFFICIENT_BUFFER);
    AllData = HeapAlloc(GetProcessHeap(), 0, Size);
    if (AllData)
    {
        Error = WmiQueryAllDataW(Block, &Size, AllData);
        ok_long(Error, ERROR_SUCCESS);
        if (Error == ERROR_SUCCESS)
            Test_AllZones(Block, AllData);
        HeapFree(GetProcessHeap(), 0, AllData);
    }

    WmiCloseBlock(Block);
}

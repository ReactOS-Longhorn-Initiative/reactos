/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for the list of MOF resources
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <wmium.h>

START_TEST(WmiMof)
{
    PMOFRESOURCEINFOW Resources = (PVOID)(ULONG_PTR)0xdeadbeef;
    PMOFRESOURCEINFOA AnsiResources;
    ULONG Error, Count = 0x55, AnsiCount, i;
    CHAR Path[MAX_PATH], Name[MAX_PATH];

    /* There is no other handle than NULL */
    Error = WmiMofEnumerateResourcesW((MOFHANDLE)(ULONG_PTR)1, &Count, &Resources);
    ok_long(Error, ERROR_INVALID_PARAMETER);
    ok_long(GetLastError(), ERROR_INVALID_PARAMETER);
    ok_long(Count, 0x55);
    ok(Resources == (PVOID)(ULONG_PTR)0xdeadbeef, "Resources = %p\n", Resources);

    SetLastError(0xdeadbeef);
    Error = WmiMofEnumerateResourcesW(NULL, &Count, &Resources);
    ok_long(Error, ERROR_SUCCESS);
    ok_long(GetLastError(), ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;

    SetLastError(0xdeadbeef);
    Error = WmiMofEnumerateResourcesA(NULL, &AnsiCount, &AnsiResources);
    ok_long(Error, ERROR_SUCCESS);
    ok_long(GetLastError(), ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
    {
        WmiFreeBuffer(Resources);
        return;
    }

    ok_long(AnsiCount, Count);
    for (i = 0; i < min(Count, AnsiCount); i++)
    {
        trace("%S in %S\n", Resources[i].ResourceName, Resources[i].ImagePath);

        /* All variables are expanded */
        ok(Resources[i].ImagePath[0] != L'%', "ImagePath = %S\n", Resources[i].ImagePath);
        ok(Resources[i].ResourceName[0] != UNICODE_NULL, "No name\n");
        ok_long(Resources[i].ResourceSize, 0);
        ok(!Resources[i].ResourceBuffer, "ResourceBuffer = %p\n", Resources[i].ResourceBuffer);

        WideCharToMultiByte(CP_ACP, 0, Resources[i].ImagePath, -1, Path, MAX_PATH, NULL, NULL);
        WideCharToMultiByte(CP_ACP, 0, Resources[i].ResourceName, -1, Name, MAX_PATH, NULL, NULL);
        ok_str(AnsiResources[i].ImagePath, Path);
        ok_str(AnsiResources[i].ResourceName, Name);
        ok_long(AnsiResources[i].ResourceSize, 0);
    }

    WmiFreeBuffer(AnsiResources);
    WmiFreeBuffer(Resources);
}

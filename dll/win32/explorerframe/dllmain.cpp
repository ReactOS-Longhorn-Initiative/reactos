/*
 * PROJECT:     ReactOS ExplorerFrame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Entry point, module lifetime and version
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "efversion.h"

static LONG ModuleReferences;

VOID
WINAPI
LockModule(VOID)
{
    InterlockedIncrement(&ModuleReferences);
}

VOID
WINAPI
UnlockModule(VOID)
{
    InterlockedDecrement(&ModuleReferences);
}

STDAPI
DllCanUnloadNow(VOID)
{
    return ModuleReferences ? S_FALSE : S_OK;
}

STDAPI
DllGetVersion(
    _Inout_ DLLVERSIONINFO *Info)
{
    if (!Info)
        return E_INVALIDARG;

    if (Info->cbSize != sizeof(*Info) && Info->cbSize != sizeof(DLLVERSIONINFO2))
        return E_INVALIDARG;

    Info->dwMajorVersion = EF_MAJOR;
    Info->dwMinorVersion = EF_MINOR;
    Info->dwBuildNumber = EF_BUILD;
    Info->dwPlatformID = DLLVER_PLATFORM_WINDOWS;

    if (Info->cbSize == sizeof(DLLVERSIONINFO2))
    {
        DLLVERSIONINFO2 *LongInfo = CONTAINING_RECORD(Info, DLLVERSIONINFO2, info1);

        LongInfo->dwFlags = 0;
        LongInfo->ullVersion = MAKEDLLVERULL(EF_MAJOR, EF_MINOR, EF_BUILD, EF_REVISION);
    }

    return S_OK;
}

EXTERN_C
BOOL
WINAPI
DllMain(
    _In_ HINSTANCE Instance,
    _In_ DWORD Reason,
    _In_opt_ PVOID Reserved)
{
    if (Reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(Instance);

    return TRUE;
}

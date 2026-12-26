/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Handle lifetime during user profile path expansion
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "shelltest.h"

START_TEST(SHGetFolderPath)
{
    const int Folder = CSIDL_PERSONAL | CSIDL_FLAG_DONT_VERIFY;
    WCHAR Path[MAX_PATH];
    DWORD Before, After;
    HANDLE Process = GetCurrentProcess();

    HRESULT hr = SHGetFolderPathW(NULL, Folder, NULL, SHGFP_TYPE_DEFAULT, Path);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    if (!GetProcessHandleCount(Process, &Before))
    {
        skip("Cannot count process handles\n");
        return;
    }

    for (UINT i = 0; i < 32; ++i)
    {
        hr = SHGetFolderPathW(NULL, Folder, NULL, SHGFP_TYPE_DEFAULT, Path);
        if (FAILED(hr))
            break;
    }
    ok_hr(hr, S_OK);

    if (!GetProcessHandleCount(Process, &After))
    {
        ok(FALSE, "GetProcessHandleCount failed with %lu\n", GetLastError());
        return;
    }
    ok(After <= Before + 1, "Handle count grew from %lu to %lu during folder lookup\n", Before, After);
}

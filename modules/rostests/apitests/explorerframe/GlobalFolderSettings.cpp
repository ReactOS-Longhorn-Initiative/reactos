/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests reading the global folder settings and refusing bad ones
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

START_TEST(GlobalFolderSettings)
{
    IGlobalFolderSettings *Settings;
    struct
    {
        DEFFOLDERSETTINGS Data;
        BYTE Guard[16];
    } Buffer, Again;
    const UINT ShortSize = FIELD_OFFSET(DEFFOLDERSETTINGS, ViewPriority);

    if (!EfStart() || !EfCreateChecked(EfFolderSettings, EF_ARGS(IGlobalFolderSettings, &Settings)))
        return;

    static const UINT BadSizes[] = { 0, 1, 8, ShortSize - 1 };
    for (UINT i = 0; i < ARRAYSIZE(BadSizes); i++)
    {
        FillMemory(&Buffer, sizeof(Buffer), 0xCC);
        ok_hr(Settings->Get(&Buffer.Data, BadSizes[i]), E_INVALIDARG);
        ok_hex(Buffer.Data.Version, 0xCCCCCCCC);
    }

    /* The size before the view priority was added */
    FillMemory(&Buffer, sizeof(Buffer), 0xCC);
    ok_hr(Settings->Get(&Buffer.Data, ShortSize), S_OK);
    ok_int(Buffer.Data.Version, DEFFOLDERSETTINGS::VER_XP);
    ok_hex(Buffer.Data.ViewPriority, 0xCCCCCCCC);

    FillMemory(&Buffer, sizeof(Buffer), 0xCC);
    ok_hr(Settings->Get(&Buffer.Data, sizeof(Buffer.Data)), S_OK);
    ok_int(Buffer.Data.Version, DEFFOLDERSETTINGS::VER_XP);
    ok_hex(Buffer.Guard[0], 0xCC);

    /* A larger buffer is cleared past the end of the structure */
    FillMemory(&Again, sizeof(Again), 0xCC);
    ok_hr(Settings->Get(&Again.Data, sizeof(Again)), S_OK);
    ok(!memcmp(&Again.Data, &Buffer.Data, sizeof(Again.Data)), "The settings changed\n");
    ok_hex(Again.Guard[0], 0);
    ok_hex(Again.Guard[ARRAYSIZE(Again.Guard) - 1], 0);

    /* Only refused calls, because a good one changes the settings of the user */
    ok_hr(Settings->Set(&Buffer.Data, sizeof(Buffer.Data), 2), E_INVALIDARG);
    ok_hr(Settings->Set(&Buffer.Data, sizeof(Buffer.Data), 0x80000000), E_INVALIDARG);
    ok_hr(Settings->Set(&Buffer.Data, ShortSize - 1, 0), E_INVALIDARG);
    ok_hr(Settings->Set(NULL, sizeof(Buffer.Data), 0), E_INVALIDARG);

    ok_hr(Settings->Get(&Again.Data, sizeof(Again.Data)), S_OK);
    ok(!memcmp(&Again.Data, &Buffer.Data, sizeof(Again.Data)), "A refused call was applied\n");
    ok_int(Settings->Release(), 0);
}

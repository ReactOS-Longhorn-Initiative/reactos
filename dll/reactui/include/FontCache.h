/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Per-process and per-thread font cache
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API FontCache
{
public:
    FontCache(_In_ FontCache const& Other);
    FontCache();
    FontCache& operator=(_In_ FontCache const& Other);

    static long __stdcall InitProcess();
    static long __stdcall InitThread();
    static void __stdcall UninitProcess();
    static void __stdcall UninitThread();

    /* Returns a cached font; the caller calls CheckInFont when done with it */
    virtual HFONT CheckOutFont(_In_z_ const wchar_t* Family, _In_ int Size, _In_ int Weight,
                               _In_ int Style, _In_ int Quality, _In_ int Angle) = 0;
    virtual void CheckInFont() = 0;

    /* Returns a pattern brush for Bitmap, cached under Key; ReleaseBrush when done */
    virtual HBRUSH AcquireBrush(_In_ HBITMAP Bitmap, _In_opt_ void* Key) = 0;
    virtual void ReleaseBrush() = 0;
};

} // namespace DirectUI

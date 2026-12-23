/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Per-process and per-thread font cache
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <strsafe.h>

namespace DirectUI
{

#define ROSUI_FONTCACHE_ENTRIES 8
#define ROSUI_FONTCACHE_CLEAN_DELAY 5000

static DWORD RosuiFontCacheSlot = TLS_OUT_OF_INDEXES;

struct RosuiCachedFont
{
    HFONT Font;
    WCHAR Family[LF_FACESIZE];
    int Size;
    int Weight;
    int Style;
    int Quality;
    int Angle;
    UINT Hits;
};

/* One per thread. Unlocked fonts and brushes are dropped a few seconds after the last use */
class RosuiFontCache : public FontCache
{
public:
    void Initialize();
    void Free();
    void Clean();

    virtual HFONT CheckOutFont(_In_z_ const wchar_t* Family, _In_ int Size, _In_ int Weight,
                               _In_ int Style, _In_ int Quality, _In_ int Angle);
    virtual void CheckInFont();
    virtual HBRUSH AcquireBrush(_In_ HBITMAP Bitmap, _In_opt_ void* Key);
    virtual void ReleaseBrush();

    static void CALLBACK CleanTimerProc(_In_opt_ HWND Window, _In_ UINT Message,
                                        _In_ UINT_PTR TimerId, _In_ DWORD Time);

private:
    void ReleaseFonts();
    void ReleaseBrushes();
    void ResetOrder();
    void ArmCleanTimer();
    static int __cdecl CompareHits(_In_ const void* First, _In_ const void* Second);

    RosuiCachedFont m_Fonts[ROSUI_FONTCACHE_ENTRIES];
    UINT m_Order[ROSUI_FONTCACHE_ENTRIES]; /* indexes into m_Fonts, most used first */
    void* m_BrushKey;
    HBRUSH m_Brush;
    bool m_IsFontLocked;
    bool m_IsBrushLocked;
    UINT_PTR m_TimerId;
};

void
RosuiFontCache::ResetOrder()
{
    UINT i;

    for (i = 0; i < ROSUI_FONTCACHE_ENTRIES; i++)
        m_Order[i] = i;
}

void
RosuiFontCache::Initialize()
{
    m_IsFontLocked = false;
    m_IsBrushLocked = false;
    m_TimerId = 1;
    ZeroMemory(m_Fonts, sizeof(m_Fonts));
    ResetOrder();
}

void
RosuiFontCache::ReleaseFonts()
{
    UINT i;

    for (i = 0; i < ROSUI_FONTCACHE_ENTRIES; i++)
    {
        if (m_Fonts[i].Font)
        {
            DeleteObject(m_Fonts[i].Font);
            m_Fonts[i].Font = NULL;
        }
    }
}

void
RosuiFontCache::ReleaseBrushes()
{
    if (!m_BrushKey)
        return;

    m_BrushKey = NULL;
    DeleteObject(m_Brush);
    m_Brush = NULL;
}

void
RosuiFontCache::Free()
{
    KillTimer(NULL, m_TimerId);
    ReleaseFonts();
    ReleaseBrushes();
    HFree(this);
}

void
RosuiFontCache::Clean()
{
    if (!m_IsFontLocked)
    {
        ReleaseFonts();
        ZeroMemory(m_Fonts, sizeof(m_Fonts));
        ResetOrder();
    }

    if (!m_IsBrushLocked)
        ReleaseBrushes();
}

void
CALLBACK
RosuiFontCache::CleanTimerProc(
    _In_opt_ HWND Window,
    _In_ UINT Message,
    _In_ UINT_PTR TimerId,
    _In_ DWORD Time)
{
    RosuiFontCache* Cache = (RosuiFontCache*)TlsGetValue(RosuiFontCacheSlot);

    if (!Cache)
        return;

    KillTimer(NULL, Cache->m_TimerId);
    Cache->Clean();
}

void
RosuiFontCache::ArmCleanTimer()
{
    m_TimerId = SetTimer(NULL, m_TimerId, ROSUI_FONTCACHE_CLEAN_DELAY, CleanTimerProc);
}

int
__cdecl
RosuiFontCache::CompareHits(
    _In_ const void* First,
    _In_ const void* Second)
{
    RosuiFontCache* Cache = (RosuiFontCache*)TlsGetValue(RosuiFontCacheSlot);

    return (int)(Cache->m_Fonts[*(const UINT*)Second].Hits -
                 Cache->m_Fonts[*(const UINT*)First].Hits);
}

HFONT
RosuiFontCache::CheckOutFont(
    _In_z_ const wchar_t* Family,
    _In_ int Size,
    _In_ int Weight,
    _In_ int Style,
    _In_ int Quality,
    _In_ int Angle)
{
    RosuiCachedFont* Entry = NULL;
    LOGFONTW FontInfo;
    UINT Rank;

    m_IsFontLocked = true;

    for (Rank = 0; Rank < ROSUI_FONTCACHE_ENTRIES; Rank++)
    {
        RosuiCachedFont* Candidate = &m_Fonts[m_Order[Rank]];

        if (Candidate->Style == Style && Candidate->Weight == Weight &&
            Candidate->Size == Size && Candidate->Quality == Quality &&
            Candidate->Angle == Angle && !_wcsicmp(Candidate->Family, Family))
        {
            Entry = Candidate;
            break;
        }
    }

    if (!Entry)
    {
        /* Replace the least used entry */
        Rank = ROSUI_FONTCACHE_ENTRIES - 1;
        Entry = &m_Fonts[m_Order[Rank]];
        if (Entry->Font)
            DeleteObject(Entry->Font);

        ZeroMemory(&FontInfo, sizeof(FontInfo));
        FontInfo.lfHeight = Size;
        FontInfo.lfWeight = Weight;
        FontInfo.lfCharSet = DEFAULT_CHARSET;
        FontInfo.lfItalic = (BYTE)(Style & 1);
        FontInfo.lfUnderline = (Style & 2) != 0;
        FontInfo.lfStrikeOut = (Style & 4) != 0;
        FontInfo.lfQuality = (BYTE)Quality;
        FontInfo.lfEscapement = Angle;
        FontInfo.lfOrientation = Angle;
        StringCchCopyW(FontInfo.lfFaceName, _countof(FontInfo.lfFaceName), Family);

        Entry->Font = CreateFontIndirectW(&FontInfo);
        Entry->Size = Size;
        Entry->Style = Style;
        Entry->Weight = Weight;
        Entry->Quality = Quality;
        Entry->Angle = Angle;
        StringCchCopyW(Entry->Family, _countof(Entry->Family), Family);
        Entry->Hits = 0;
    }

    Entry->Hits++;
    if (Rank && Entry->Hits >= m_Fonts[m_Order[Rank - 1]].Hits)
        qsort(m_Order, ROSUI_FONTCACHE_ENTRIES, sizeof(m_Order[0]), CompareHits);

    ArmCleanTimer();
    return Entry->Font;
}

void
RosuiFontCache::CheckInFont()
{
    m_IsFontLocked = false;
}

HBRUSH
RosuiFontCache::AcquireBrush(
    _In_ HBITMAP Bitmap,
    _In_opt_ void* Key)
{
    HBRUSH Brush;

    if (Key == m_BrushKey)
    {
        Brush = m_Brush;
    }
    else
    {
        ReleaseBrushes();
        Brush = CreatePatternBrush(Bitmap);
        if (Brush)
        {
            m_BrushKey = Key;
            m_Brush = Brush;
        }
    }

    ArmCleanTimer();
    m_IsBrushLocked = true;
    return Brush;
}

void
RosuiFontCache::ReleaseBrush()
{
    m_IsBrushLocked = false;
}

FontCache::FontCache(
    _In_ FontCache const& Other)
{
}

FontCache::FontCache()
{
}

FontCache&
FontCache::operator=(
    _In_ FontCache const& Other)
{
    return *this;
}

long
WINAPI
FontCache::InitProcess()
{
    if (RosuiFontCacheSlot != TLS_OUT_OF_INDEXES)
        return S_OK;

    RosuiFontCacheSlot = TlsAlloc();
    if (RosuiFontCacheSlot == TLS_OUT_OF_INDEXES)
        return HRESULT_FROM_WIN32(GetLastError());

    return S_OK;
}

long
WINAPI
FontCache::InitThread()
{
    RosuiFontCache* Cache;
    HRESULT hr;

    /* Hosts may set up the thread before the process */
    hr = InitProcess();
    if (FAILED(hr))
        return hr;

    /* InitThread may run more than once on a thread; keep the first cache */
    if (TlsGetValue(RosuiFontCacheSlot))
        return S_OK;

    Cache = HNewAndZero<RosuiFontCache>();
    if (!Cache)
        return E_OUTOFMEMORY;

    Cache->Initialize();
    if (!TlsSetValue(RosuiFontCacheSlot, Cache))
    {
        Cache->Free();
        return HRESULT_FROM_WIN32(GetLastError());
    }

    return S_OK;
}

void
WINAPI
FontCache::UninitProcess()
{
    if (RosuiFontCacheSlot == TLS_OUT_OF_INDEXES)
        return;

    TlsFree(RosuiFontCacheSlot);
    RosuiFontCacheSlot = TLS_OUT_OF_INDEXES;
}

void
WINAPI
FontCache::UninitThread()
{
    RosuiFontCache* Cache;

    if (RosuiFontCacheSlot == TLS_OUT_OF_INDEXES)
        return;

    Cache = (RosuiFontCache*)TlsGetValue(RosuiFontCacheSlot);
    if (!Cache)
        return;

    TlsSetValue(RosuiFontCacheSlot, NULL);
    Cache->Free();
}

FontCache*
WINAPI
RosuiGetThreadFontCache()
{
    if (RosuiFontCacheSlot == TLS_OUT_OF_INDEXES)
        return NULL;

    return (FontCache*)TlsGetValue(RosuiFontCacheSlot);
}

} // namespace DirectUI

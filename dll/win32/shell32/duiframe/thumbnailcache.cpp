/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Local thumbnail cache and shared bitmaps
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include <strsafe.h>
#include "thumbnailcache.h"

namespace
{
const DWORD CacheVersion = 1;
const DWORD CacheLimit = 16 * 1024 * 1024;

CComAutoCriticalSection CacheLock;
CHeapPtr<BYTE> Memory;
DWORD MemorySize;

struct CacheEntry
{
    WTS_THUMBNAILID Id;
    DWORD Offset;
    UINT Edge;
    UINT Width;
    UINT Height;
    SIZE Original;
    DWORD Alpha;
};

struct CacheIndex
{
    DWORD Version;
    DWORD NextOffset;
    DWORD NextEntry;
    CacheEntry Entries[256];
};

static HRESULT
OpenCache(
    _Out_ CHandle &File,
    _In_ bool Write)
{
    WCHAR Path[MAX_PATH];
    int Folder = CSIDL_LOCAL_APPDATA | (Write ? CSIDL_FLAG_CREATE : 0);
    HRESULT hr = SHGetFolderPathW(NULL, Folder, NULL, SHGFP_TYPE_CURRENT, Path);
    if (hr != S_OK)
        return E_FAIL;
    hr = StringCchCatW(Path, _countof(Path), L"\\ReactOS");
    if (FAILED(hr))
        return hr;
    if (Write && !CreateDirectoryW(Path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return HRESULT_FROM_WIN32(GetLastError());

    hr = StringCchCatW(Path, _countof(Path), L"\\ThumbCache.db");
    if (FAILED(hr))
        return hr;
    HANDLE Handle = CreateFileW(Path, Write ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ,
                                Write ? 0 : FILE_SHARE_READ, NULL, Write ? OPEN_ALWAYS : OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, NULL);
    if (Handle == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());
    File.Attach(Handle);
    return S_OK;
}

static bool
ReadBlock(
    _In_opt_ HANDLE File,
    _In_ DWORD Offset,
    _Out_writes_bytes_(Size) void *Data,
    _In_ DWORD Size)
{
    if (!File)
    {
        if (Offset > MemorySize || Size > MemorySize - Offset)
            return false;
        CopyMemory(Data, Memory + Offset, Size);
        return true;
    }

    DWORD Read;
    return SetFilePointer(File, Offset, NULL, FILE_BEGIN) == Offset &&
           ReadFile(File, Data, Size, &Read, NULL) && Read == Size;
}

static bool
ReadIndex(
    _In_opt_ HANDLE File,
    _Out_ CacheIndex &Index)
{
    return ReadBlock(File, 0, &Index, sizeof(Index)) &&
           Index.Version == CacheVersion && Index.NextEntry < _countof(Index.Entries) &&
           Index.NextOffset >= sizeof(Index) && Index.NextOffset <= CacheLimit;
}

static bool
ValidEntry(
    _In_ const CacheEntry &Entry)
{
    return Entry.Edge && Entry.Edge <= 1024 && Entry.Width && Entry.Width <= Entry.Edge &&
           Entry.Height && Entry.Height <= Entry.Edge && Entry.Alpha <= WTSAT_ARGB &&
           Entry.Offset >= sizeof(CacheIndex) &&
           Entry.Offset <= CacheLimit - Entry.Width * Entry.Height * sizeof(DWORD);
}

static bool
WriteBlock(
    _In_opt_ HANDLE File,
    _In_ DWORD Offset,
    _In_reads_bytes_(Size) const void *Data,
    _In_ DWORD Size)
{
    if (!File)
    {
        if (Offset > CacheLimit || Size > CacheLimit - Offset)
            return false;
        if (Offset + Size > MemorySize)
        {
            if (!Memory.Reallocate(Offset + Size))
                return false;
            MemorySize = Offset + Size;
        }
        CopyMemory(Memory + Offset, Data, Size);
        return true;
    }

    DWORD Written;
    return SetFilePointer(File, Offset, NULL, FILE_BEGIN) == Offset &&
           WriteFile(File, Data, Size, &Written, NULL) && Written == Size;
}
}

bool
LoadThumbnail(
    _In_ UINT Edge,
    _In_ WTS_FLAGS Flags,
    _Inout_ Thumbnail &Image)
{
    CComCritSecLock<CComAutoCriticalSection> Lock(CacheLock);
    CHandle File;
    CacheIndex Index;
    if ((!MemorySize && FAILED(OpenCache(File, false))) || !ReadIndex(File, Index))
        return false;

    const CacheEntry *Best = NULL;
    for (const auto &Entry : Index.Entries)
    {
        if (!ValidEntry(Entry) || memcmp(&Entry.Id, &Image.Id, sizeof(Entry.Id)))
            continue;
        if ((Flags & WTS_IDEALCACHESIZEONLY) && Entry.Edge != Edge)
            continue;
        if (Entry.Edge < Edge && !(Flags & (WTS_INCACHEONLY | WTS_FASTEXTRACT)))
            continue;

        // Prefer the smallest sufficient image, then the largest available fallback.
        if (!Best || (Best->Edge < Edge && Entry.Edge > Best->Edge) ||
            (Entry.Edge >= Edge && Entry.Edge < Best->Edge))
            Best = &Entry;
    }
    if (!Best)
        return false;

    BITMAPINFO Info = {};
    Info.bmiHeader.biSize = sizeof(Info.bmiHeader);
    Info.bmiHeader.biWidth = Best->Width;
    Info.bmiHeader.biHeight = -static_cast<LONG>(Best->Height);
    Info.bmiHeader.biPlanes = 1;
    Info.bmiHeader.biBitCount = 32;
    void *Bits;
    HBITMAP Bitmap = CreateDIBSection(NULL, &Info, DIB_RGB_COLORS, &Bits, NULL, 0);
    if (!Bitmap)
        return false;

    DWORD Size = Best->Width * Best->Height * sizeof(DWORD);
    if (!ReadBlock(File, Best->Offset, Bits, Size))
    {
        DeleteObject(Bitmap);
        return false;
    }

    Image.Bitmap = Bitmap;
    Image.Original = Best->Original;
    Image.Alpha = static_cast<WTS_ALPHATYPE>(Best->Alpha);
    Image.Flags = WTS_CACHED;
    if (Best->Edge < Edge)
        Image.Flags |= WTS_LOWQUALITY;
    return true;
}

bool
SaveThumbnail(
    _In_ UINT Edge,
    _In_ const Thumbnail &Image)
{
    BITMAP Bitmap;
    if (GetObjectW(Image.Bitmap, sizeof(Bitmap), &Bitmap) != sizeof(Bitmap) ||
        !Bitmap.bmBits || Bitmap.bmBitsPixel != 32 || Bitmap.bmWidth <= 0 || Bitmap.bmHeight <= 0 ||
        Bitmap.bmWidth > 1024 || Bitmap.bmHeight > 1024 || Bitmap.bmWidthBytes != Bitmap.bmWidth * 4)
        return false;

    CComCritSecLock<CComAutoCriticalSection> Lock(CacheLock);
    CHandle File;
    // Keep the same bounded index in memory for read-only profiles such as LiveCD.
    if (!MemorySize && OpenCache(File, true) == HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION))
        return false;

    CacheIndex Index;
    if (!ReadIndex(File, Index))
    {
        ZeroMemory(&Index, sizeof(Index));
        Index.Version = CacheVersion;
        Index.NextOffset = sizeof(Index);
    }

    DWORD Size = Bitmap.bmWidthBytes * Bitmap.bmHeight;
    if (Size > CacheLimit - Index.NextOffset)
        Index.NextOffset = sizeof(Index);

    CacheEntry NewEntry = { Image.Id, Index.NextOffset, Edge, static_cast<UINT>(Bitmap.bmWidth),
                            static_cast<UINT>(Bitmap.bmHeight), Image.Original, Image.Alpha };
    if (!ValidEntry(NewEntry))
        return false;

    // Invalidate overwritten ranges before publishing the new pixel data.
    Index.NextOffset += Size;
    for (auto &Entry : Index.Entries)
    {
        if (!ValidEntry(Entry))
            continue;
        DWORD End = Entry.Offset + Entry.Width * Entry.Height * sizeof(DWORD);
        if ((Entry.Offset < Index.NextOffset && End > NewEntry.Offset) ||
            (Entry.Edge == Edge && !memcmp(&Entry.Id, &Image.Id, sizeof(Entry.Id))))
            Entry = {};
    }

    DWORD Slot = Index.NextEntry;
    Index.NextEntry = (Slot + 1) % _countof(Index.Entries);
    if (!WriteBlock(File, 0, &Index, sizeof(Index)) ||
        !WriteBlock(File, NewEntry.Offset, Bitmap.bmBits, Size))
        return false;

    DWORD Position = FIELD_OFFSET(CacheIndex, Entries) + Slot * sizeof(NewEntry);
    return WriteBlock(File, Position, &NewEntry, sizeof(NewEntry));
}

CSharedBitmap::~CSharedBitmap()
{
    if (m_Bitmap)
        DeleteObject(m_Bitmap);
}

STDMETHODIMP
CSharedBitmap::GetSharedBitmap(
    _Out_ HBITMAP *Bitmap)
{
    if (!Bitmap)
        return E_POINTER;
    *Bitmap = m_Bitmap;
    return m_Bitmap ? S_OK : E_UNEXPECTED;
}

STDMETHODIMP
CSharedBitmap::GetSize(
    _Out_ SIZE *Size)
{
    if (!Size)
        return E_POINTER;
    if (!m_Bitmap)
        return E_UNEXPECTED;
    *Size = m_Size;
    return S_OK;
}

STDMETHODIMP
CSharedBitmap::GetFormat(
    _Out_ WTS_ALPHATYPE *Alpha)
{
    if (!Alpha)
        return E_POINTER;
    if (!m_Bitmap)
        return E_UNEXPECTED;
    *Alpha = m_Alpha;
    return S_OK;
}

STDMETHODIMP
CSharedBitmap::InitializeBitmap(
    _In_ HBITMAP Bitmap,
    _In_ WTS_ALPHATYPE Alpha)
{
    BITMAP Info;
    if (!Bitmap || GetObjectW(Bitmap, sizeof(Info), &Info) != sizeof(Info) || !Info.bmBits)
        return E_INVALIDARG;

    if (m_Bitmap && m_Bitmap != Bitmap)
        DeleteObject(m_Bitmap);
    m_Bitmap = Bitmap;
    m_Alpha = Alpha;
    m_Size = { Info.bmWidth, Info.bmHeight };
    return S_OK;
}

STDMETHODIMP
CSharedBitmap::Detach(
    _Out_ HBITMAP *Bitmap)
{
    HRESULT hr = GetSharedBitmap(Bitmap);
    if (SUCCEEDED(hr))
        m_Bitmap = NULL;
    return hr;
}

static HRESULT
GetThumbnailResult(
    _Inout_ Thumbnail &Image,
    _COM_Outptr_opt_ ISharedBitmap **Bitmap,
    _Out_opt_ WTS_CACHEFLAGS *CacheFlags)
{
    HRESULT hr = S_OK;
    if (Bitmap)
    {
        CComPtr<ISharedBitmap> Shared;
        hr = CComCreator<CComObject<CSharedBitmap>>::CreateInstance(
            NULL, IID_ISharedBitmap, reinterpret_cast<void **>(&Shared));
        if (SUCCEEDED(hr))
            hr = Shared->InitializeBitmap(Image.Bitmap, Image.Alpha);
        if (SUCCEEDED(hr))
        {
            *Bitmap = Shared.Detach();
            Image.Bitmap = NULL;
        }
    }
    if (Image.Bitmap)
        DeleteObject(Image.Bitmap);
    if (SUCCEEDED(hr) && CacheFlags)
        *CacheFlags = Image.Flags;
    return hr;
}

STDMETHODIMP
CThumbnailCache::GetThumbnail(
    _In_ IShellItem *Item,
    _In_ UINT Edge,
    _In_ WTS_FLAGS Flags,
    _COM_Outptr_opt_ ISharedBitmap **Bitmap,
    _Out_opt_ WTS_CACHEFLAGS *CacheFlags,
    _Out_opt_ WTS_THUMBNAILID *Id)
{
    if (Bitmap)
        *Bitmap = NULL;
    if (CacheFlags)
        *CacheFlags = WTS_DEFAULT;
    if (Id)
        *Id = {};
    if (!Item)
        return E_INVALIDARG;

    Thumbnail Image = {};
    HRESULT hr = ReadShellThumbnail(Item, Edge, Flags, NULL, Image);
    if (FAILED(hr))
        return hr;
    hr = GetThumbnailResult(Image, Bitmap, CacheFlags);
    if (SUCCEEDED(hr) && Id)
        *Id = Image.Id;
    return hr;
}

STDMETHODIMP
CThumbnailCache::GetThumbnailByID(
    _In_ WTS_THUMBNAILID Id,
    _In_ UINT Edge,
    _COM_Outptr_opt_ ISharedBitmap **Bitmap,
    _Out_opt_ WTS_CACHEFLAGS *CacheFlags)
{
    if (Bitmap)
        *Bitmap = NULL;
    if (CacheFlags)
        *CacheFlags = WTS_DEFAULT;

    Thumbnail Image = {};
    Image.Id = Id;
    HRESULT hr = ReadShellThumbnail(NULL, Edge, WTS_INCACHEONLY, NULL, Image);
    if (FAILED(hr))
        return hr;
    return GetThumbnailResult(Image, Bitmap, CacheFlags);
}

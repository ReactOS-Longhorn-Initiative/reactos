/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Thumbnail cache and shared bitmap tests
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "shelltest.h"
#include <thumbcache.h>
#include <strsafe.h>

static HBITMAP CreateImage()
{
    BITMAPINFO Info = {};
    Info.bmiHeader.biSize = sizeof(Info.bmiHeader);
    Info.bmiHeader.biWidth = 16;
    Info.bmiHeader.biHeight = -8;
    Info.bmiHeader.biPlanes = 1;
    Info.bmiHeader.biBitCount = 32;
    void *Bits;
    return CreateDIBSection(NULL, &Info, DIB_RGB_COLORS, &Bits, NULL, 0);
}

static void
CheckBitmap(
    _In_ ISharedBitmap *Image,
    _In_ LONG Width,
    _In_ LONG Height,
    _In_ WTS_ALPHATYPE Expected)
{
    SIZE Size = {};
    WTS_ALPHATYPE Alpha = WTSAT_UNKNOWN;
    HBITMAP Bitmap = NULL;
    ok_hr(Image->GetSize(&Size), S_OK);
    ok_long(Size.cx, Width);
    ok_long(Size.cy, Height);
    ok_hr(Image->GetFormat(&Alpha), S_OK);
    ok_int(Alpha, Expected);
    ok_hr(Image->GetSharedBitmap(&Bitmap), S_OK);
    BITMAP Info = {};
    ok_int(GetObjectW(Bitmap, sizeof(Info), &Info), sizeof(Info));
    ok_long(Info.bmWidth, Width);
    ok_long(Info.bmHeight, Height);
}

static void TestSharedBitmap()
{
    CComPtr<ISharedBitmap> Image;
    HRESULT hr = CoCreateInstance(CLSID_SharedBitmap, NULL, CLSCTX_INPROC_SERVER,
                                  IID_ISharedBitmap, reinterpret_cast<void **>(&Image));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    HBITMAP Bitmap = NULL;
    SIZE Size;
    WTS_ALPHATYPE Alpha;
    ok_hr(Image->GetSharedBitmap(&Bitmap), E_UNEXPECTED);
    ok_hr(Image->GetSize(&Size), E_UNEXPECTED);
    ok_hr(Image->GetFormat(&Alpha), E_UNEXPECTED);
    ok_hr(Image->Detach(&Bitmap), E_UNEXPECTED);

    HBITMAP First = CreateImage();
    hr = Image->InitializeBitmap(First, WTSAT_ARGB);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
    {
        DeleteObject(First);
        return;
    }

    CheckBitmap(Image, 16, 8, WTSAT_ARGB);
    ok_hr(Image->GetSharedBitmap(&Bitmap), S_OK);
    ok(Bitmap == First, "Unexpected shared bitmap\n");
    ok_hr(Image->Detach(&Bitmap), S_OK);
    ok(Bitmap == First, "Unexpected detached bitmap\n");
    ok_hr(Image->GetSize(&Size), E_UNEXPECTED);

    HBITMAP Second = CreateImage();
    hr = Image->InitializeBitmap(Second, WTSAT_RGB);
    ok_hr(hr, S_OK);
    Image.Release();
    BITMAP Info;
    ok_int(GetObjectW(First, sizeof(Info), &Info), sizeof(Info));
    ok_int(GetObjectW(Second, sizeof(Info), &Info), 0);
    DeleteObject(First);
    if (FAILED(hr))
        DeleteObject(Second);
}

static bool
WriteImage(
    _In_ PCWSTR Path,
    _In_ UINT Height,
    _In_ DWORD Creation)
{
    HANDLE File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, Creation, FILE_ATTRIBUTE_NORMAL, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return false;

    BITMAPFILEHEADER Header = {};
    BITMAPINFOHEADER Info = {};
    DWORD Row[320];
    for (DWORD &Pixel : Row)
        Pixel = 0x004080c0;
    Header.bfType = 0x4d42;
    Header.bfOffBits = sizeof(Header) + sizeof(Info);
    Header.bfSize = Header.bfOffBits + sizeof(Row) * Height;
    Info.biSize = sizeof(Info);
    Info.biWidth = _countof(Row);
    Info.biHeight = Height;
    Info.biPlanes = 1;
    Info.biBitCount = 32;

    DWORD Written;
    bool Success = WriteFile(File, &Header, sizeof(Header), &Written, NULL) && Written == sizeof(Header) &&
                   WriteFile(File, &Info, sizeof(Info), &Written, NULL) && Written == sizeof(Info);
    for (UINT i = 0; Success && i < Height; ++i)
        Success = WriteFile(File, Row, sizeof(Row), &Written, NULL) && Written == sizeof(Row);
    if (Success && Creation == TRUNCATE_EXISTING)
    {
        FILETIME Modified;
        GetSystemTimeAsFileTime(&Modified);
        ULARGE_INTEGER Time;
        Time.LowPart = Modified.dwLowDateTime;
        Time.HighPart = Modified.dwHighDateTime;
        Time.QuadPart += 40000000;
        Modified.dwLowDateTime = Time.LowPart;
        Modified.dwHighDateTime = Time.HighPart;
        ok(SetFileTime(File, NULL, NULL, &Modified), "Cannot advance last write time\n");
    }
    CloseHandle(File);
    if (!Success && Creation == CREATE_NEW)
        DeleteFileW(Path);
    return Success;
}

static HRESULT
OpenItem(
    _In_ PCWSTR Path,
    _COM_Outptr_ IShellItem **Item)
{
    CComHeapPtr<ITEMIDLIST> Pidl;
    HRESULT hr = SHParseDisplayName(Path, NULL, &Pidl, 0, NULL);
    return FAILED(hr) ? hr : SHCreateShellItem(NULL, NULL, Pidl, Item);
}

static void
TestCache(
    _In_ PCWSTR Path)
{
    CComPtr<IShellItem> Item;
    HRESULT hr = OpenItem(Path, &Item);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    CComPtr<IThumbnailCache> Cache;
    hr = CoCreateInstance(CLSID_LocalThumbnailCache, NULL, CLSCTX_INPROC_SERVER,
                          IID_IThumbnailCache, reinterpret_cast<void **>(&Cache));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    WTS_THUMBNAILID Empty = {}, Id = {};
    WTS_CACHEFLAGS Flags = WTS_CACHED;
    CComPtr<ISharedBitmap> Image;
    ok_hr(Cache->GetThumbnailByID(Empty, 64, &Image, &Flags), STG_E_FILENOTFOUND);
    ok(!Image, "Unexpected image for an empty ID\n");
    ok_int(Flags, WTS_DEFAULT);
    ok_hr(Cache->GetThumbnail(Item, 64, WTS_INCACHEONLY | WTS_FORCEEXTRACTION, NULL, NULL, NULL), E_INVALIDARG);
    ok_hr(Cache->GetThumbnail(Item, 64, WTS_INCACHEONLY, &Image, &Flags, &Id), STG_E_FILENOTFOUND);
    ok(!Image, "Unexpected image on a cache miss\n");
    ok_int(Flags, WTS_DEFAULT);

    ok_hr(Cache->GetThumbnail(Item, 64, WTS_FASTEXTRACT | WTS_SKIPFASTEXTRACT, NULL, NULL, NULL), E_INVALIDARG);
    ok_hr(Cache->GetThumbnail(Item, 64, WTS_FASTEXTRACT, &Image, NULL, NULL), WTS_E_FASTEXTRACTIONNOTSUPPORTED);
    ok(!Image, "Unexpected embedded thumbnail in a bitmap\n");

    WTS_FLAGS Extract = WTS_SCALETOREQUESTEDSIZE | WTS_EXTRACTINPROC;
    hr = Cache->GetThumbnail(Item, 64, Extract | WTS_EXTRACTDONOTCACHE, &Image, &Flags, &Id);
    ok_hr(hr, S_OK);
    ok_int(Flags, WTS_DEFAULT);
    ok(!memcmp(&Id, &Empty, sizeof(Id)), "Uncached extraction returned a cache ID\n");
    if (Image)
        CheckBitmap(Image, 64, 32, WTSAT_RGB);
    Image.Release();
    ok_hr(Cache->GetThumbnail(Item, 64, WTS_INCACHEONLY, NULL, NULL, NULL), STG_E_FILENOTFOUND);

    hr = Cache->GetThumbnail(Item, 64, Extract, &Image, &Flags, &Id);
    ok_hr(hr, S_OK);
    ok_int(Flags, WTS_CACHED);
    ok(memcmp(&Id, &Empty, sizeof(Id)) != 0, "No cache ID\n");
    if (!Image)
        return;
    CheckBitmap(Image, 64, 32, WTSAT_RGB);
    HBITMAP Detached = NULL;
    ok_hr(Image->Detach(&Detached), S_OK);
    Image.Release();
    ok(DeleteObject(Detached), "Detached bitmap was released with the wrapper\n");

    Cache.Release();
    hr = CoCreateInstance(CLSID_LocalThumbnailCache, NULL, CLSCTX_INPROC_SERVER,
                          IID_IThumbnailCache, reinterpret_cast<void **>(&Cache));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    WTS_FLAGS Lookup = WTS_INCACHEONLY | WTS_SCALETOREQUESTEDSIZE;
    WTS_THUMBNAILID Found = {};
    hr = Cache->GetThumbnail(Item, 48, Lookup, &Image, &Flags, &Found);
    ok_hr(hr, S_OK);
    ok_int(Flags, WTS_CACHED);
    ok(!memcmp(&Id, &Found, sizeof(Id)), "The ID changed across requests\n");
    if (Image)
        CheckBitmap(Image, 48, 24, WTSAT_RGB);
    Image.Release();

    hr = Cache->GetThumbnailByID(Id, 256, &Image, &Flags);
    ok_hr(hr, S_OK);
    ok_int(Flags, WTS_CACHED | WTS_LOWQUALITY);
    ok(Image != NULL, "Missing low quality thumbnail\n");
    Image.Release();
    ok_hr(Cache->GetThumbnail(Item, 64, Lookup, NULL, NULL, NULL), S_OK);
    ok_hr(Cache->GetThumbnail(Item, 64, WTS_FASTEXTRACT, NULL, NULL, NULL), S_OK);
    hr = Cache->GetThumbnail(Item, 256, Extract | WTS_FORCEEXTRACTION, &Image, &Flags, &Found);
    ok_hr(hr, S_OK);
    ok_int(Flags, WTS_CACHED);
    ok(!memcmp(&Id, &Found, sizeof(Id)), "Forced extraction changed the ID\n");
    if (Image)
        CheckBitmap(Image, 256, 128, WTSAT_RGB);
    Image.Release();
    ok_hr(Cache->GetThumbnailByID(Id, 256, &Image, &Flags), S_OK);
    ok_int(Flags, WTS_CACHED);
    if (Image)
        CheckBitmap(Image, 256, 128, WTSAT_RGB);
    Image.Release();

    Item.Release();
    if (!WriteImage(Path, 80, TRUNCATE_EXISTING))
    {
        ok(FALSE, "Cannot rewrite the source bitmap\n");
        return;
    }
    hr = OpenItem(Path, &Item);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;
    ok_hr(Cache->GetThumbnail(Item, 64, Lookup, NULL, NULL, NULL), STG_E_FILENOTFOUND);
    hr = Cache->GetThumbnail(Item, 64, Extract, &Image, &Flags, &Found);
    ok_hr(hr, S_OK);
    ok(memcmp(&Id, &Found, sizeof(Id)) != 0, "Rewritten file reused its old ID\n");
    if (Image)
        CheckBitmap(Image, 64, 16, WTSAT_RGB);
}

START_TEST(ThumbnailCache)
{
    HRESULT hr = CoInitialize(NULL);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    TestSharedBitmap();
    WCHAR Directory[MAX_PATH], Path[MAX_PATH];
    DWORD Length = GetTempPathW(_countof(Directory), Directory);
    if (Length && Length < _countof(Directory) &&
        SUCCEEDED(StringCchPrintfW(Path, _countof(Path), L"%srosthumb%lx%lx.bmp",
                                   Directory, GetCurrentProcessId(), GetTickCount())) &&
        WriteImage(Path, 160, CREATE_NEW))
    {
        TestCache(Path);
        ok(DeleteFileW(Path), "Cannot remove test image, error %lu\n", GetLastError());
    }
    else
        skip("Cannot create a test image\n");
    CoUninitialize();
}

/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Thumbnail providers and image decoding for shell view previews
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include <strsafe.h>
#include "thumbnailcache.h"
#include <initguid.h>
#include <wincodec.h>
#include "viewframe.h"
#include "thumbnail.h"

class CThumbnailReader
{
    UINT m_Edge;
    IFrameWorkItem *m_Work;
    WTS_ALPHATYPE m_Alpha = WTSAT_UNKNOWN;

    HBITMAP
    ReadProviderThumbnail(
        _In_ IShellItem *Item);

    HBITMAP
    ScaleThumbnail(
        _In_ IWICImagingFactory *Factory,
        _In_ IWICBitmapSource *Input,
        _In_ UINT Width,
        _In_ UINT Height);

public:
    CThumbnailReader(
        _In_ UINT Edge,
        _In_opt_ IFrameWorkItem *Work) :
        m_Edge(Edge), m_Work(Work)
    {
    }

    WTS_ALPHATYPE GetAlpha() const
    {
        return m_Alpha;
    }

    bool Cancelled()
    {
        BOOL Ready;
        return m_Work && SUCCEEDED(m_Work->GetDispatchable(&Ready)) && !Ready;
    }

    HBITMAP
    TakeBitmap(
        _In_ HRESULT Result,
        _In_opt_ HBITMAP Bitmap,
        _In_ WTS_ALPHATYPE Alpha,
        _In_ bool Normalize = true);

    HBITMAP
    Extract(
        _In_ IShellItem *Item,
        _In_ PCWSTR Path,
        _In_ bool Fast,
        _Out_ SIZE *Dimensions);
};

HBITMAP
CThumbnailReader::ReadProviderThumbnail(
    _In_ IShellItem *Item)
{
    CComPtr<IThumbnailProvider> Provider;
    if (SUCCEEDED(Item->BindToHandler(NULL, BHID_ThumbnailHandler, IID_IThumbnailProvider,
                                      reinterpret_cast<void **>(&Provider))) && Provider && !Cancelled())
    {
        HBITMAP Bitmap = NULL;
        WTS_ALPHATYPE Alpha = WTSAT_UNKNOWN;
        HRESULT hr = Provider->GetThumbnail(m_Edge, &Bitmap, &Alpha);
        HBITMAP Result = TakeBitmap(hr, Bitmap, Alpha);
        if (Result)
        {
            if (Alpha == WTSAT_RGB || Alpha == WTSAT_ARGB)
                m_Alpha = Alpha;
            return Result;
        }
    }

    CComPtr<IExtractImage> Extractor;
    if (Cancelled() ||
        FAILED(Item->BindToHandler(NULL, BHID_ThumbnailHandler, IID_IExtractImage,
                                   reinterpret_cast<void **>(&Extractor))) || !Extractor || Cancelled())
        return NULL;

    WCHAR Location[MAX_PATH] = {};
    DWORD Priority = IEIT_PRIORITY_NORMAL;
    DWORD Flags = IEIFLAG_ASPECT | IEIFLAG_OFFLINE;
    SIZE Size = { static_cast<LONG>(m_Edge), static_cast<LONG>(m_Edge) };
    HRESULT hr = Extractor->GetLocation(Location, _countof(Location), &Priority, &Size, 32, &Flags);
    if ((FAILED(hr) && hr != E_PENDING) || Cancelled())
        return NULL;

    HBITMAP Bitmap = NULL;
    hr = Extractor->Extract(&Bitmap);
    return TakeBitmap(hr, Bitmap, WTSAT_UNKNOWN);
}

HBITMAP
CThumbnailReader::TakeBitmap(
    _In_ HRESULT Result,
    _In_opt_ HBITMAP Bitmap,
    _In_ WTS_ALPHATYPE Alpha,
    _In_ bool Normalize)
{
    if (!Bitmap)
        return NULL;

    BITMAP Info;
    HBITMAP Image = NULL;
    if (SUCCEEDED(Result) && !Cancelled() && GetObjectW(Bitmap, sizeof(Info), &Info) == sizeof(Info) &&
        Info.bmWidth > 0 && Info.bmHeight > 0)
    {
        if (!Normalize && static_cast<UINT>(Info.bmWidth) <= m_Edge &&
            static_cast<UINT>(Info.bmHeight) <= m_Edge)
            return Bitmap;

        CComPtr<IWICImagingFactory> Factory;
        CComPtr<IWICBitmap> Source;
        bool IgnoreAlpha = Alpha == WTSAT_RGB || Info.bmBitsPixel != 32;
        WICBitmapAlphaChannelOption Mode = IgnoreAlpha ? WICBitmapIgnoreAlpha : WICBitmapUsePremultipliedAlpha;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                        IID_IWICImagingFactory, reinterpret_cast<void **>(&Factory))) &&
            SUCCEEDED(Factory->CreateBitmapFromHBITMAP(Bitmap, NULL, Mode, &Source)))
        {
            Image = ScaleThumbnail(Factory, Source, Info.bmWidth, Info.bmHeight);
        }
    }

    DeleteObject(Bitmap);
    return Image;
}

HBITMAP
CThumbnailReader::Extract(
    _In_ IShellItem *Item,
    _In_ PCWSTR Path,
    _In_ bool Fast,
    _Out_ SIZE *Dimensions)
{
    HBITMAP Bitmap = Fast ? NULL : ReadProviderThumbnail(Item);
    if (Cancelled() || !PathMatchSpecW(Path, L"*.bmp;*.png;*.jpg;*.jpeg;*.gif;*.tif;*.tiff"))
        return Bitmap;

    CComPtr<IWICImagingFactory> Factory;
    CComPtr<IWICBitmapDecoder> Decoder;
    CComPtr<IWICBitmapFrameDecode> Frame;
    UINT Width, Height;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                IID_IWICImagingFactory, reinterpret_cast<void **>(&Factory))) ||
        FAILED(Factory->CreateDecoderFromFilename(Path, NULL, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, &Decoder)) ||
        FAILED(Decoder->GetFrame(0, &Frame)) || FAILED(Frame->GetSize(&Width, &Height)) ||
        !Width || !Height || Width > INT_MAX || Height > INT_MAX)
        return Bitmap;

    // The handler bitmap can be cropped or scaled. Report the file dimensions.
    Dimensions->cx = Width;
    Dimensions->cy = Height;
    if (Bitmap)
        return Bitmap;

    if (Fast)
    {
        CComPtr<IWICBitmapSource> Embedded;
        if (FAILED(Frame->GetThumbnail(&Embedded)) && FAILED(Decoder->GetThumbnail(&Embedded)))
            return NULL;
        if (!Embedded || FAILED(Embedded->GetSize(&Width, &Height)) || !Width || !Height ||
            Width > INT_MAX || Height > INT_MAX)
            return NULL;
        return ScaleThumbnail(Factory, Embedded, Width, Height);
    }
    return ScaleThumbnail(Factory, Frame, Width, Height);
}

HBITMAP
CThumbnailReader::ScaleThumbnail(
    _In_ IWICImagingFactory *Factory,
    _In_ IWICBitmapSource *Input,
    _In_ UINT Width,
    _In_ UINT Height)
{
    if (Cancelled())
        return NULL;

    CComPtr<IWICBitmapSource> Source(Input);
    UINT Edge = m_Edge;
    UINT Longest = Width > Height ? Width : Height;
    if (Longest > Edge)
    {
        CComPtr<IWICBitmapScaler> Scaler;
        Width = MulDiv(Width, Edge, Longest);
        Height = MulDiv(Height, Edge, Longest);
        if (!Width)
            Width = 1;
        if (!Height)
            Height = 1;
        if (FAILED(Factory->CreateBitmapScaler(&Scaler)) ||
            FAILED(Scaler->Initialize(Input, Width, Height, WICBitmapInterpolationModeLinear)))
            return NULL;
        Source = Scaler.p;
    }

    CComPtr<IWICFormatConverter> Converter;
    if (FAILED(Factory->CreateFormatConverter(&Converter)) ||
        FAILED(Converter->Initialize(Source, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                     NULL, 0, WICBitmapPaletteTypeCustom)))
        return NULL;

    BITMAPINFO Info = {};
    Info.bmiHeader.biSize = sizeof(Info.bmiHeader);
    Info.bmiHeader.biWidth = Width;
    Info.bmiHeader.biHeight = -static_cast<LONG>(Height);
    Info.bmiHeader.biPlanes = 1;
    Info.bmiHeader.biBitCount = 32;
    void *Pixels;
    HBITMAP Bitmap = CreateDIBSection(NULL, &Info, DIB_RGB_COLORS, &Pixels, NULL, 0);
    if (!Bitmap)
        return NULL;
    if (Cancelled() ||
        FAILED(Converter->CopyPixels(NULL, Width * 4, Width * Height * 4, static_cast<BYTE *>(Pixels))))
    {
        DeleteObject(Bitmap);
        return NULL;
    }
    return Bitmap;
}

static UINT
CacheEdge(
    _In_ UINT Edge)
{
    static const UINT Sizes[] = { 16, 32, 48, 96, 256, 1024 };
    for (UINT Size : Sizes)
    {
        if (Edge <= Size)
            return Size;
    }
    return 1024;
}

static bool
GetImageId(
    _In_ PCWSTR Path,
    _Out_ WTS_THUMBNAILID *Id)
{
    WIN32_FILE_ATTRIBUTE_DATA Info;
    if (!GetFileAttributesExW(Path, GetFileExInfoStandard, &Info) ||
        (Info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return false;

    struct
    {
        FILETIME Created;
        FILETIME Modified;
        DWORD High;
        DWORD Low;
        WCHAR Path[MAX_PATH];
    } Key = { Info.ftCreationTime, Info.ftLastWriteTime, Info.nFileSizeHigh, Info.nFileSizeLow };
    if (FAILED(StringCchCopyW(Key.Path, _countof(Key.Path), Path)))
        return false;
    CharUpperBuffW(Key.Path, lstrlenW(Key.Path));
    return SUCCEEDED(HashData(reinterpret_cast<const BYTE *>(&Key), sizeof(Key), Id->rgbKey, sizeof(Id->rgbKey)));
}

static WTS_ALPHATYPE
DetectAlpha(
    _In_ HBITMAP Bitmap)
{
    BITMAP Info;
    if (!GetObjectW(Bitmap, sizeof(Info), &Info) || !Info.bmBits || Info.bmBitsPixel != 32)
        return WTSAT_UNKNOWN;

    const DWORD *Pixels = static_cast<const DWORD *>(Info.bmBits);
    for (LONG i = 0; i < Info.bmWidth * Info.bmHeight; ++i)
    {
        if (Pixels[i] < 0xff000000)
            return WTSAT_ARGB;
    }
    return WTSAT_RGB;
}

HRESULT
ReadShellThumbnail(
    _In_opt_ IShellItem *Item,
    _In_ UINT Edge,
    _In_ WTS_FLAGS Flags,
    _In_opt_ IFrameWorkItem *Work,
    _Inout_ Thumbnail &Image)
{
    if ((Flags & WTS_INCACHEONLY) &&
        (Flags & (WTS_FORCEEXTRACTION | WTS_EXTRACTDONOTCACHE | WTS_FASTEXTRACT |
                  WTS_SKIPFASTEXTRACT | WTS_EXTRACTINPROC)))
        return E_INVALIDARG;
    if ((Flags & WTS_FASTEXTRACT) && (Flags & WTS_SKIPFASTEXTRACT))
        return E_INVALIDARG;

    CComHeapPtr<WCHAR> Path;
    bool Cacheable = true;
    if (Item)
    {
        HRESULT hr = Item->GetDisplayName(SIGDN_FILESYSPATH, &Path);
        if (FAILED(hr) || !Path || PathIsNetworkPathW(Path) || PathIsDirectoryW(Path))
            return WTS_E_FAILEDEXTRACTION;
        Cacheable = GetImageId(Path, &Image.Id);
    }

    UINT Bucket = CacheEdge(Edge);
    UINT Target = Edge && (Flags & WTS_SCALETOREQUESTEDSIZE) ? min(Edge, Bucket) : Bucket;
    CThumbnailReader Scaler(Target, Work);
    if (Scaler.Cancelled())
        return E_ABORT;

    if (!Cacheable || (Flags & WTS_FORCEEXTRACTION) || !LoadThumbnail(Bucket, Flags, Image))
    {
        if (!Item || (Flags & WTS_INCACHEONLY))
            return STG_E_FILENOTFOUND;
        if (Flags & WTS_REQUIRESURROGATE)
            return WTS_E_SURROGATEUNAVAILABLE;

        bool Store = Cacheable && !(Flags & WTS_EXTRACTDONOTCACHE);
        bool Fast = !!(Flags & WTS_FASTEXTRACT);
        UINT ExtractSize = Store || !Edge ? Bucket : min(Edge, Bucket);
        CThumbnailReader Reader(ExtractSize, Work);
        Image.Bitmap = Reader.Extract(Item, Path, Fast, &Image.Original);
        if (!Image.Bitmap)
        {
            if (Reader.Cancelled())
                return E_ABORT;
            return Fast ? WTS_E_FASTEXTRACTIONNOTSUPPORTED : WTS_E_FAILEDEXTRACTION;
        }

        // A provider can finish after the source has changed or disappeared.
        WTS_THUMBNAILID Current;
        if (Reader.Cancelled() || (Cacheable && (!GetImageId(Path, &Current) ||
                                                memcmp(&Current, &Image.Id, sizeof(Current)))))
        {
            DeleteObject(Image.Bitmap);
            Image.Bitmap = NULL;
            return E_ABORT;
        }

        Image.Alpha = Reader.GetAlpha();
        if (Image.Alpha == WTSAT_UNKNOWN)
            Image.Alpha = DetectAlpha(Image.Bitmap);

        if (Store && SaveThumbnail(Bucket, Image))
            Image.Flags = WTS_CACHED;
        else
            Image.Id = {};
    }

    Image.Bitmap = Scaler.TakeBitmap(S_OK, Image.Bitmap, WTSAT_UNKNOWN, false);
    if (!Image.Bitmap)
        return Scaler.Cancelled() ? E_ABORT : WTS_E_FAILEDEXTRACTION;
    return S_OK;
}

HBITMAP
ReadPreviewBitmap(
    _In_ IShellItem *Item,
    _In_ UINT Edge,
    _In_ IFrameWorkItem *Work,
    _Out_ SIZE *Dimensions)
{
    *Dimensions = {};
    if (!Edge)
        return NULL;

    Thumbnail Image = {};
    WTS_FLAGS Flags = WTS_SCALETOREQUESTEDSIZE;
    if (SHRestricted(REST_NOTHUMBNAILCACHE))
        Flags |= WTS_EXTRACTDONOTCACHE;
    if (FAILED(ReadShellThumbnail(Item, Edge, Flags, Work, Image)))
        return NULL;
    *Dimensions = Image.Original;
    return Image.Bitmap;
}

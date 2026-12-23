/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     PNG decoding without COM, for themes drawn before the codecs are registered
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "CUxImage.hpp"

#include <zlib.h>

namespace
{

const BYTE PngSignature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };

enum
{
    PngGray = 0,
    PngRgb = 2,
    PngPalette = 3,
    PngGrayAlpha = 4,
    PngRgba = 6,
};

/* What the chunks before the image data say */
struct PNG_HEADER
{
    ULONG Width;
    ULONG Height;
    BYTE ColorType;
    BYTE Channels;
    BYTE Palette[256][4];       /* RGBA */
    ULONG PaletteCount;
};

ULONG
ReadBigEndian(
    _In_reads_bytes_(4) const BYTE* pb)
{
    return ((ULONG)pb[0] << 24) | ((ULONG)pb[1] << 16) | ((ULONG)pb[2] << 8) | pb[3];
}

BYTE
Paeth(
    _In_ BYTE Left,
    _In_ BYTE Up,
    _In_ BYTE UpLeft)
{
    int p = (int)Left + Up - UpLeft;
    int pa = abs(p - Left);
    int pb = abs(p - Up);
    int pc = abs(p - UpLeft);

    if (pa <= pb && pa <= pc)
        return Left;
    return (pb <= pc) ? Up : UpLeft;
}

/* Undoes the filter of every row in place; each row starts with its filter type */
bool
Unfilter(
    _Inout_updates_bytes_(Height * (1 + RowBytes)) BYTE* pb,
    _In_ ULONG Height,
    _In_ ULONG RowBytes,
    _In_ ULONG PixelBytes)
{
    BYTE* Prior = NULL;
    ULONG y, x;

    for (y = 0; y < Height; y++)
    {
        BYTE Filter = pb[0];
        BYTE* Row = pb + 1;

        for (x = 0; x < RowBytes; x++)
        {
            BYTE Left = (x >= PixelBytes) ? Row[x - PixelBytes] : 0;
            BYTE Up = Prior ? Prior[x] : 0;
            BYTE UpLeft = (Prior && x >= PixelBytes) ? Prior[x - PixelBytes] : 0;

            switch (Filter)
            {
                case 0: break;
                case 1: Row[x] = (BYTE)(Row[x] + Left); break;
                case 2: Row[x] = (BYTE)(Row[x] + Up); break;
                case 3: Row[x] = (BYTE)(Row[x] + ((Left + Up) >> 1)); break;
                case 4: Row[x] = (BYTE)(Row[x] + Paeth(Left, Up, UpLeft)); break;
                default: return false;
            }
        }

        Prior = Row;
        pb += 1 + RowBytes;
    }
    return true;
}

BYTE
Premultiply(
    _In_ BYTE Value,
    _In_ BYTE Alpha)
{
    return (BYTE)((Value * Alpha + 127) / 255);
}

/* Turns the unfiltered rows into premultiplied BGRA, as the GDI+ path gives */
void
StorePixels(
    _In_ const PNG_HEADER* Header,
    _In_ const BYTE* pb,
    _In_ ULONG RowBytes,
    _Out_ CUxImage* pOut)
{
    ULONG y, x;

    for (y = 0; y < Header->Height; y++)
    {
        const BYTE* Row = pb + y * (1 + RowBytes) + 1;
        BYTE* Dst = pOut->Bits() + (SIZE_T)y * pOut->Stride();

        for (x = 0; x < Header->Width; x++, Dst += 4)
        {
            BYTE r, g, b, a = 255;

            switch (Header->ColorType)
            {
                case PngGray:
                    r = g = b = Row[x];
                    break;
                case PngGrayAlpha:
                    r = g = b = Row[x * 2];
                    a = Row[x * 2 + 1];
                    break;
                case PngRgb:
                    r = Row[x * 3];
                    g = Row[x * 3 + 1];
                    b = Row[x * 3 + 2];
                    break;
                case PngPalette:
                {
                    const BYTE* Entry = (Row[x] < Header->PaletteCount) ? Header->Palette[Row[x]] : Header->Palette[0];
                    r = Entry[0];
                    g = Entry[1];
                    b = Entry[2];
                    a = Entry[3];
                    break;
                }
                default:
                    r = Row[x * 4];
                    g = Row[x * 4 + 1];
                    b = Row[x * 4 + 2];
                    a = Row[x * 4 + 3];
                    break;
            }

            Dst[0] = Premultiply(b, a);
            Dst[1] = Premultiply(g, a);
            Dst[2] = Premultiply(r, a);
            Dst[3] = a;
        }
    }
}

/* Reads IHDR, PLTE and tRNS and gathers the IDAT chunks into one buffer */
HRESULT
ReadChunks(
    _In_reads_bytes_(cb) const BYTE* pb,
    _In_ DWORD cb,
    _Out_ PNG_HEADER* Header,
    _Outptr_result_bytebuffer_(*pcbData) BYTE** ppData,
    _Out_ DWORD* pcbData)
{
    DWORD Pos = sizeof(PngSignature);
    BYTE* Data = NULL;
    DWORD cbData = 0;
    bool HaveHeader = false;

    *ppData = NULL;
    *pcbData = 0;
    memset(Header, 0, sizeof(*Header));

    while (Pos + 12 <= cb)
    {
        ULONG Length = ReadBigEndian(pb + Pos);
        const BYTE* Type = pb + Pos + 4;
        const BYTE* Body = pb + Pos + 8;

        if (Length > cb - Pos - 12)
            break;

        if (!memcmp(Type, "IHDR", 4) && Length >= 13)
        {
            Header->Width = ReadBigEndian(Body);
            Header->Height = ReadBigEndian(Body + 4);
            Header->ColorType = Body[9];

            /* Eight bits per sample, deflate, adaptive filtering and no interlacing are what themes use */
            if (Body[8] != 8 || Body[10] != 0 || Body[11] != 0 || Body[12] != 0)
                break;
            switch (Header->ColorType)
            {
                case PngGray: Header->Channels = 1; break;
                case PngGrayAlpha: Header->Channels = 2; break;
                case PngRgb: Header->Channels = 3; break;
                case PngPalette: Header->Channels = 1; break;
                case PngRgba: Header->Channels = 4; break;
                default: break;
            }
            HaveHeader = Header->Channels != 0;
        }
        else if (!memcmp(Type, "PLTE", 4))
        {
            ULONG i;

            Header->PaletteCount = min(Length / 3, 256ul);
            for (i = 0; i < Header->PaletteCount; i++)
            {
                Header->Palette[i][0] = Body[i * 3];
                Header->Palette[i][1] = Body[i * 3 + 1];
                Header->Palette[i][2] = Body[i * 3 + 2];
                Header->Palette[i][3] = 255;
            }
        }
        else if (!memcmp(Type, "tRNS", 4) && Header->ColorType == PngPalette)
        {
            ULONG i;

            for (i = 0; i < Length && i < Header->PaletteCount; i++)
                Header->Palette[i][3] = Body[i];
        }
        else if (!memcmp(Type, "IDAT", 4))
        {
            BYTE* Grown = (BYTE*)ThemeHeapAlloc(0, cbData + Length);
            if (!Grown)
            {
                ThemeHeapFree(Data);
                return E_OUTOFMEMORY;
            }
            if (Data)
            {
                memcpy(Grown, Data, cbData);
                ThemeHeapFree(Data);
            }
            memcpy(Grown + cbData, Body, Length);
            Data = Grown;
            cbData += Length;
        }
        else if (!memcmp(Type, "IEND", 4))
        {
            break;
        }

        Pos += 12 + Length;
    }

    if (!HaveHeader || !Data || !Header->Width || !Header->Height ||
        Header->Width > 0x4000 || Header->Height > 0x4000 ||
        (Header->ColorType == PngPalette && !Header->PaletteCount))
    {
        ThemeHeapFree(Data);
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }

    *ppData = Data;
    *pcbData = cbData;
    return S_OK;
}

}

/* Decodes the PNGs themes carry; anything else is left to the caller's other decoders */
HRESULT
UxDecodePng(
    _In_reads_bytes_(cbBits) const void* pvBits,
    _In_ DWORD cbBits,
    _Out_ CUxImage* pOut)
{
    PNG_HEADER Header;
    BYTE* Data;
    DWORD cbData;
    BYTE* Raw;
    ULONG RowBytes;
    uLongf cbRaw;
    HRESULT hr;

    if (cbBits < sizeof(PngSignature) || memcmp(pvBits, PngSignature, sizeof(PngSignature)))
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    hr = ReadChunks((const BYTE*)pvBits, cbBits, &Header, &Data, &cbData);
    if (FAILED(hr))
        return hr;

    RowBytes = Header.Width * Header.Channels;
    cbRaw = (uLongf)Header.Height * (1 + RowBytes);
    Raw = (BYTE*)ThemeHeapAlloc(0, cbRaw);
    if (!Raw)
    {
        ThemeHeapFree(Data);
        return E_OUTOFMEMORY;
    }

    if (uncompress(Raw, &cbRaw, Data, cbData) != Z_OK ||
        cbRaw != (uLongf)Header.Height * (1 + RowBytes) ||
        !Unfilter(Raw, Header.Height, RowBytes, Header.Channels))
    {
        hr = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }
    else
    {
        hr = pOut->Create((int)Header.Width, (int)Header.Height);
        if (SUCCEEDED(hr))
            StorePixels(&Header, Raw, RowBytes, pOut);
    }

    ThemeHeapFree(Raw);
    ThemeHeapFree(Data);
    return hr;
}

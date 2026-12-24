/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: PNG and BMP images
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#include <zlib.h>

#define BMP_FILE_HEADER_SIZE    14
#define BMP_INFO_HEADER_SIZE    40
#define BMP_RGB                 0
#define BMP_BITFIELDS           3
#define BMP_ALPHABITFIELDS      6

#define PNG_GRAY        0
#define PNG_RGB         2
#define PNG_PALETTE     3
#define PNG_GRAY_ALPHA  4
#define PNG_RGB_ALPHA   6

#define MAX_IMAGE_SIDE  32767

static const UCHAR PngSignature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };

/** The parts of a PNG file the decoder needs. */
typedef struct _PNG_INFO
{
    ULONG Width;
    ULONG Height;
    ULONG Depth;
    ULONG ColorType;
    ULONG Channels;
    BOOLEAN IsInterlaced;
    UCHAR Palette[256][4];
    ULONG PaletteCount;
    BOOLEAN HasTransparency;
    USHORT KeyColor[3];
} PNG_INFO, *PPNG_INFO;

static
voidpf
ZlibAllocate(
    _In_opt_ voidpf Context,
    _In_ uInt Count,
    _In_ uInt Size)
{
    UNREFERENCED_PARAMETER(Context);

    return Allocate((SIZE_T)Count * Size);
}

static
VOID
ZlibFree(
    _In_opt_ voidpf Context,
    _In_ voidpf Block)
{
    UNREFERENCED_PARAMETER(Context);
    UNREFERENCED_PARAMETER(Block);
}

static
BOOLEAN
Inflate(
    _In_ PCBUFFER Packed,
    _Out_writes_(Size) PUCHAR Data,
    _In_ SIZE_T Size)
{
    z_stream Stream;
    int Status;

    memset(&Stream, 0, sizeof(Stream));
    Stream.zalloc = ZlibAllocate;
    Stream.zfree = ZlibFree;
    Stream.next_in = Packed->Data;
    Stream.avail_in = (uInt)Packed->Size;
    Stream.next_out = Data;
    Stream.avail_out = (uInt)Size;
    if (inflateInit(&Stream) != Z_OK)
        return FALSE;
    Status = inflate(&Stream, Z_FINISH);
    inflateEnd(&Stream);
    return (Status == Z_STREAM_END || Status == Z_BUF_ERROR || Status == Z_OK) && !Stream.avail_out;
}

static
ULONG
LoadBigUlong(
    _In_reads_bytes_(4) const UCHAR *Data)
{
    return ((ULONG)Data[0] << 24) | ((ULONG)Data[1] << 16) | ((ULONG)Data[2] << 8) | Data[3];
}

static
VOID
StoreBigUlong(
    _Out_writes_(4) PUCHAR Data,
    _In_ ULONG Value)
{
    Data[0] = (UCHAR)(Value >> 24);
    Data[1] = (UCHAR)(Value >> 16);
    Data[2] = (UCHAR)(Value >> 8);
    Data[3] = (UCHAR)Value;
}

/** Predicts a byte from its left, upper and upper left neighbors. */
static
UCHAR
PredictPaeth(
    _In_ UCHAR Left,
    _In_ UCHAR Up,
    _In_ UCHAR Corner)
{
    int ToLeft = abs((int)Up - Corner);
    int ToUp = abs((int)Left - Corner);
    int ToCorner = abs((int)Left + Up - 2 * Corner);

    if (ToLeft <= ToUp && ToLeft <= ToCorner)
        return Left;
    return ToUp <= ToCorner ? Up : Corner;
}

/** Returns what a filter predicts for one byte of a row. Up is NULL for the first row. */
static
UCHAR
PredictByte(
    _In_ ULONG Filter,
    _In_ const UCHAR *Row,
    _In_opt_ const UCHAR *Up,
    _In_ SIZE_T Index,
    _In_ ULONG Step)
{
    UCHAR Left = Index >= Step ? Row[Index - Step] : 0;
    UCHAR Above = Up ? Up[Index] : 0;
    UCHAR Corner = Up && Index >= Step ? Up[Index - Step] : 0;

    switch (Filter)
    {
        case 1:
            return Left;
        case 2:
            return Above;
        case 3:
            return (UCHAR)((Left + Above) / 2);
        case 4:
            return PredictPaeth(Left, Above, Corner);
    }
    return 0;
}

/** Reads one sample of a row, any bit depth. */
static
ULONG
ReadSample(
    _In_ const PNG_INFO *Info,
    _In_ const UCHAR *Row,
    _In_ SIZE_T Index)
{
    ULONG Shift;

    if (Info->Depth == 16)
        return ((ULONG)Row[2 * Index] << 8) | Row[2 * Index + 1];
    if (Info->Depth == 8)
        return Row[Index];
    Shift = 8 - Info->Depth * (ULONG)(Index % (8 / Info->Depth) + 1);
    return (Row[Index * Info->Depth / 8] >> Shift) & ((1u << Info->Depth) - 1);
}

static
UCHAR
ScaleSample(
    _In_ const PNG_INFO *Info,
    _In_ ULONG Sample)
{
    if (Info->Depth == 16)
        return (UCHAR)(Sample >> 8);
    return (UCHAR)(Sample * 255 / ((1u << Info->Depth) - 1));
}

static
BOOLEAN
ConvertPngPixel(
    _In_ const PNG_INFO *Info,
    _In_ const UCHAR *Row,
    _In_ ULONG X,
    _Out_writes_(4) PUCHAR Pixel)
{
    ULONG Samples[4] = { 0 };
    ULONG i;

    for (i = 0; i < Info->Channels; i++)
        Samples[i] = ReadSample(Info, Row, (SIZE_T)X * Info->Channels + i);

    Pixel[3] = 255;
    switch (Info->ColorType)
    {
        case PNG_PALETTE:
            if (Samples[0] >= Info->PaletteCount)
                return FALSE;
            memcpy(Pixel, Info->Palette[Samples[0]], 4);
            break;

        case PNG_GRAY:
        case PNG_GRAY_ALPHA:
            Pixel[0] = Pixel[1] = Pixel[2] = ScaleSample(Info, Samples[0]);
            if (Info->ColorType == PNG_GRAY_ALPHA)
                Pixel[3] = ScaleSample(Info, Samples[1]);
            else if (Info->HasTransparency && Samples[0] == Info->KeyColor[0])
                Pixel[3] = 0;
            break;

        default:
            for (i = 0; i < Info->Channels; i++)
                Pixel[i] = ScaleSample(Info, Samples[i]);
            if (Info->ColorType == PNG_RGB && Info->HasTransparency && Samples[0] == Info->KeyColor[0] &&
                Samples[1] == Info->KeyColor[1] && Samples[2] == Info->KeyColor[2])
            {
                Pixel[3] = 0;
            }
            break;
    }
    return TRUE;
}

static
PCSTR
ReadPngHeader(
    _In_reads_bytes_(Size) const UCHAR *Data,
    _In_ ULONG Size,
    _Out_ PPNG_INFO Info)
{
    memset(Info, 0, sizeof(*Info));
    if (Size != 13)
        return "PNG header has the wrong size";
    Info->Width = LoadBigUlong(Data);
    Info->Height = LoadBigUlong(Data + 4);
    Info->Depth = Data[8];
    Info->ColorType = Data[9];
    Info->IsInterlaced = Data[12] == 1;
    if (!Info->Width || !Info->Height || Info->Width > MAX_IMAGE_SIDE || Info->Height > MAX_IMAGE_SIDE)
        return "PNG size is not 1 to 32767";
    if (Data[10] || Data[11] || Data[12] > 1)
        return "unknown PNG compression, filter or interlace method";

    switch (Info->ColorType)
    {
        case PNG_GRAY:
        case PNG_PALETTE:
            Info->Channels = 1;
            break;
        case PNG_GRAY_ALPHA:
            Info->Channels = 2;
            break;
        case PNG_RGB:
            Info->Channels = 3;
            break;
        case PNG_RGB_ALPHA:
            Info->Channels = 4;
            break;
        default:
            return "unknown PNG color type";
    }
    if (Info->Depth != 8 && !(Info->Depth == 16 && Info->ColorType != PNG_PALETTE) &&
        !((Info->Depth == 1 || Info->Depth == 2 || Info->Depth == 4) && Info->Channels == 1))
    {
        return "unknown PNG bit depth";
    }
    return NULL;
}

/** Reads the chunks of a PNG file and joins the compressed data. */
static
PCSTR
ReadPngChunks(
    _In_ PCBUFFER File,
    _Out_ PPNG_INFO Info,
    _Out_ PBUFFER Packed)
{
    SIZE_T Position = sizeof(PngSignature);
    BOOLEAN IsFirst = TRUE;
    PCSTR Problem;
    ULONG i;

    memset(Info, 0, sizeof(*Info));
    memset(Packed, 0, sizeof(*Packed));
    for (;;)
    {
        const UCHAR *Chunk = File->Data + Position;
        const UCHAR *Data = Chunk + 8;
        ULONG Size;

        if (File->Size - Position < 12)
            return "PNG file ends early";
        Size = LoadBigUlong(Chunk);
        if (Size > File->Size - Position - 12)
            return "PNG chunk passes the end of the file";
        if (LoadBigUlong(Data + Size) != crc32(crc32(0, NULL, 0), Chunk + 4, Size + 4))
            return "PNG checksum is wrong";
        Position += (SIZE_T)Size + 12;

        if (IsFirst != !memcmp(Chunk + 4, "IHDR", 4))
            return "PNG header is not the first chunk";
        if (IsFirst)
        {
            Problem = ReadPngHeader(Data, Size, Info);
            if (Problem)
                return Problem;
            IsFirst = FALSE;
        }
        else if (!memcmp(Chunk + 4, "PLTE", 4))
        {
            Info->PaletteCount = Size / 3;
            if (Info->PaletteCount > 256)
                return "PNG palette is too long";
            for (i = 0; i < Info->PaletteCount; i++)
            {
                memcpy(Info->Palette[i], Data + 3 * i, 3);
                Info->Palette[i][3] = 255;
            }
        }
        else if (!memcmp(Chunk + 4, "tRNS", 4))
        {
            Info->HasTransparency = TRUE;
            if (Info->ColorType == PNG_PALETTE)
            {
                for (i = 0; i < Size && i < Info->PaletteCount; i++)
                    Info->Palette[i][3] = Data[i];
            }
            else
            {
                for (i = 0; i < 3 && 2 * i + 1 < Size; i++)
                    Info->KeyColor[i] = (USHORT)((Data[2 * i] << 8) | Data[2 * i + 1]);
            }
        }
        else if (!memcmp(Chunk + 4, "IDAT", 4))
        {
            AppendBytes(Packed, Data, Size);
        }
        else if (!memcmp(Chunk + 4, "IEND", 4))
        {
            return NULL;
        }
    }
}

static
PCSTR
DecodePng(
    _In_ PCBUFFER File,
    _Out_ PIMAGE Image)
{
    /* Start and step of the seven Adam7 passes; the last row is an image without interlacing */
    static const UCHAR Passes[8][4] =
    {
        { 0, 0, 8, 8 }, { 4, 0, 8, 8 }, { 0, 4, 4, 8 }, { 2, 0, 4, 4 },
        { 0, 2, 2, 4 }, { 1, 0, 2, 2 }, { 0, 1, 1, 2 }, { 0, 0, 1, 1 }
    };
    PNG_INFO Info;
    BUFFER Packed;
    PCSTR Problem = ReadPngChunks(File, &Info, &Packed);
    ULONG First, Last, Pass, Step, X, Y;
    SIZE_T Total = 0, i;
    PUCHAR Data;

    if (Problem)
        return Problem;
    First = Info.IsInterlaced ? 0 : 7;
    Last = Info.IsInterlaced ? 6 : 7;
    Step = Info.Channels * Info.Depth / 8;
    if (!Step)
        Step = 1;

    for (Pass = First; Pass <= Last; Pass++)
    {
        ULONG Width = (Info.Width + Passes[Pass][2] - 1 - Passes[Pass][0]) / Passes[Pass][2];
        ULONG Height = (Info.Height + Passes[Pass][3] - 1 - Passes[Pass][1]) / Passes[Pass][3];

        if (Width)
            Total += (((SIZE_T)Width * Info.Channels * Info.Depth + 7) / 8 + 1) * Height;
    }
    Data = Allocate(Total);
    if (!Inflate(&Packed, Data, Total))
        return "PNG data is damaged";

    Image->Width = Info.Width;
    Image->Height = Info.Height;
    Image->Pixels = Allocate((SIZE_T)Info.Width * Info.Height * 4);
    for (Pass = First; Pass <= Last; Pass++)
    {
        ULONG Width = (Info.Width + Passes[Pass][2] - 1 - Passes[Pass][0]) / Passes[Pass][2];
        ULONG Height = (Info.Height + Passes[Pass][3] - 1 - Passes[Pass][1]) / Passes[Pass][3];
        SIZE_T Stride = ((SIZE_T)Width * Info.Channels * Info.Depth + 7) / 8;
        const UCHAR *Up = NULL;

        if (!Width)
            continue;
        for (Y = 0; Y < Height; Y++)
        {
            ULONG Filter = *Data++;

            if (Filter > 4)
                return "unknown PNG filter";
            for (i = 0; i < Stride; i++)
                Data[i] = (UCHAR)(Data[i] + PredictByte(Filter, Data, Up, i, Step));
            for (X = 0; X < Width; X++)
            {
                SIZE_T Target = (SIZE_T)(Passes[Pass][1] + Y * Passes[Pass][3]) * Info.Width +
                                Passes[Pass][0] + X * Passes[Pass][2];

                if (!ConvertPngPixel(&Info, Data, X, Image->Pixels + 4 * Target))
                    return "PNG pixel is outside the palette";
            }
            Up = Data;
            Data += Stride;
        }
    }
    return NULL;
}

/** Extracts the bits of a channel mask and scales them to a byte. */
static
UCHAR
ExtractChannel(
    _In_ ULONG Pixel,
    _In_ ULONG Mask)
{
    if (!Mask)
        return 0;
    while (!(Mask & 1))
    {
        Mask >>= 1;
        Pixel >>= 1;
    }
    return (UCHAR)((ULONGLONG)(Pixel & Mask) * 255 / Mask);
}

static
PCSTR
DecodeBmp(
    _In_ PCBUFFER File,
    _Out_ PIMAGE Image)
{
    const UCHAR *Info = File->Data + BMP_FILE_HEADER_SIZE;
    ULONG Masks[4] = { 0xFF0000, 0xFF00, 0xFF, 0xFF000000 };
    ULONG HeaderSize, Depth, Compression, ColorCount, X, Y, i;
    SIZE_T Offset, Palette, Stride;
    LONG Height;

    if (File->Size < BMP_FILE_HEADER_SIZE + BMP_INFO_HEADER_SIZE)
        return "BMP file is too short";
    Offset = LoadUlong(File->Data + 10);
    HeaderSize = LoadUlong(Info);
    Image->Width = LoadUlong(Info + 4);
    Height = (LONG)LoadUlong(Info + 8);
    Image->Height = Height < 0 ? 0u - (ULONG)Height : (ULONG)Height;
    Depth = LoadUshort(Info + 14);
    Compression = LoadUlong(Info + 16);
    ColorCount = LoadUlong(Info + 32);
    if (HeaderSize < BMP_INFO_HEADER_SIZE || HeaderSize > File->Size - BMP_FILE_HEADER_SIZE)
        return "BMP header has the wrong size";
    if (!Image->Width || !Image->Height || Image->Width > MAX_IMAGE_SIDE || Image->Height > MAX_IMAGE_SIDE)
        return "BMP size is not 1 to 32767";
    if (Compression != BMP_RGB && Compression != BMP_BITFIELDS && Compression != BMP_ALPHABITFIELDS)
        return "compressed BMP files are not supported";
    if (Depth != 1 && Depth != 4 && Depth != 8 && Depth != 16 && Depth != 24 && Depth != 32)
        return "unknown BMP bit depth";

    Palette = BMP_FILE_HEADER_SIZE + (SIZE_T)HeaderSize;
    if (Depth <= 8 && (!ColorCount || ColorCount > (1u << Depth)))
        ColorCount = 1u << Depth;
    if (Depth <= 8 && Palette + 4 * (SIZE_T)ColorCount > File->Size)
        return "BMP file is too short";
    if (Depth == 16)
    {
        Masks[0] = 0x7C00;
        Masks[1] = 0x3E0;
        Masks[2] = 0x1F;
        Masks[3] = 0;
    }
    if (Compression != BMP_RGB)
    {
        ULONG Count = Compression == BMP_ALPHABITFIELDS || HeaderSize >= 56 ? 4 : 3;

        if (File->Size < BMP_FILE_HEADER_SIZE + BMP_INFO_HEADER_SIZE + 4 * (SIZE_T)Count)
            return "BMP file is too short";
        Masks[3] = 0;
        for (i = 0; i < Count; i++)
            Masks[i] = LoadUlong(Info + BMP_INFO_HEADER_SIZE + 4 * i);
    }

    Stride = ((SIZE_T)Image->Width * Depth + 31) / 32 * 4;
    if (Offset > File->Size || (File->Size - Offset) / Stride < Image->Height)
        return "BMP file is too short";
    Image->Pixels = Allocate((SIZE_T)Image->Width * Image->Height * 4);
    for (Y = 0; Y < Image->Height; Y++)
    {
        const UCHAR *Row = File->Data + Offset + Stride * (Height < 0 ? Y : Image->Height - 1 - Y);
        PUCHAR Pixel = Image->Pixels + (SIZE_T)Y * Image->Width * 4;

        for (X = 0; X < Image->Width; X++, Pixel += 4)
        {
            ULONG Value;

            Pixel[3] = 255;
            if (Depth <= 8)
            {
                Value = (Row[X * Depth / 8] >> (8 - Depth * (X % (8 / Depth) + 1))) & ((1u << Depth) - 1);
                if (Value >= ColorCount)
                    return "BMP pixel is outside the palette";
                Pixel[0] = File->Data[Palette + 4 * Value + 2];
                Pixel[1] = File->Data[Palette + 4 * Value + 1];
                Pixel[2] = File->Data[Palette + 4 * Value];
            }
            else if (Depth == 24)
            {
                Pixel[0] = Row[3 * X + 2];
                Pixel[1] = Row[3 * X + 1];
                Pixel[2] = Row[3 * X];
            }
            else
            {
                Value = Depth == 16 ? LoadUshort(Row + 2 * X) : LoadUlong(Row + 4 * X);
                for (i = 0; i < 3; i++)
                    Pixel[i] = ExtractChannel(Value, Masks[i]);
                if (Masks[3])
                    Pixel[3] = ExtractChannel(Value, Masks[3]);
            }
        }
    }

    /* Many tools leave the fourth byte at zero, which means there is no alpha channel */
    if (Depth == 32 && Compression == BMP_RGB)
    {
        SIZE_T Count = (SIZE_T)Image->Width * Image->Height, Index;

        for (Index = 0; Index < Count && !Image->Pixels[4 * Index + 3]; Index++);
        if (Index == Count)
        {
            for (Index = 0; Index < Count; Index++)
                Image->Pixels[4 * Index + 3] = 255;
        }
    }
    return NULL;
}

/**
 * Decodes a PNG or BMP file.
 *
 * @param Where  Property that names the file, for messages.
 * @param Path   Path for messages.
 */
VOID
DecodeImage(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Path,
    _In_ PCBUFFER File,
    _Out_ PIMAGE Image)
{
    PCSTR Problem = "not a PNG or BMP file";
    SIZE_T Count, i;

    memset(Image, 0, sizeof(*Image));
    if (File->Size >= sizeof(PngSignature) && !memcmp(File->Data, PngSignature, sizeof(PngSignature)))
        Problem = DecodePng(File, Image);
    else if (File->Size >= 2 && !memcmp(File->Data, "BM", 2))
        Problem = DecodeBmp(File, Image);
    if (Problem)
        Fail(Where, "%s: %s", Path, Problem);

    Count = (SIZE_T)Image->Width * Image->Height;
    for (i = 0; i < Count && !Image->HasAlpha; i++)
        Image->HasAlpha = Image->Pixels[4 * i + 3] != 255;
}

/** Fails when uxtheme cannot load a file from an IMAGE resource. */
VOID
CheckImageFormat(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Path,
    _In_ PCBUFFER File)
{
    if (File->Size >= sizeof(PngSignature) && !memcmp(File->Data, PngSignature, sizeof(PngSignature)))
        return;
    if (File->Size < BMP_FILE_HEADER_SIZE + BMP_INFO_HEADER_SIZE || memcmp(File->Data, "BM", 2))
        Fail(Where, "%s: not a PNG or BMP file", Path);
    if (LoadUshort(File->Data + BMP_FILE_HEADER_SIZE + 14) != 24 &&
        LoadUshort(File->Data + BMP_FILE_HEADER_SIZE + 14) != 32)
    {
        //Fail(Where, "%s: Windows only loads BMP files with 24 or 32 bits per pixel", Path);
    }
}

static
VOID
AppendPngChunk(
    _Inout_ PBUFFER File,
    _In_z_ PCSTR Type,
    _In_reads_bytes_opt_(Size) const VOID *Data,
    _In_ SIZE_T Size)
{
    SIZE_T Start = File->Size;
    UCHAR Number[4];

    StoreBigUlong(Number, (ULONG)Size);
    AppendBytes(File, Number, sizeof(Number));
    AppendBytes(File, Type, 4);
    if (Size)
        AppendBytes(File, Data, Size);
    StoreBigUlong(Number, (ULONG)crc32(crc32(0, NULL, 0), File->Data + Start + 4, (uInt)(Size + 4)));
    AppendBytes(File, Number, sizeof(Number));
}

/** Picks the filter that leaves the smallest differences and appends the filtered row. */
static
VOID
AppendFilteredRow(
    _Inout_ PBUFFER Raw,
    _In_ const UCHAR *Row,
    _In_opt_ const UCHAR *Up,
    _In_ SIZE_T Stride,
    _In_ ULONG Step)
{
    ULONG Filter, Best = 0;
    ULONGLONG BestSum = ~(ULONGLONG)0;
    SIZE_T i;
    UCHAR Byte;

    for (Filter = 0; Filter <= 4; Filter++)
    {
        ULONGLONG Sum = 0;

        for (i = 0; i < Stride; i++)
        {
            Byte = (UCHAR)(Row[i] - PredictByte(Filter, Row, Up, i, Step));
            Sum += Byte < 128 ? Byte : 256 - Byte;
        }
        if (Sum < BestSum)
        {
            BestSum = Sum;
            Best = Filter;
        }
    }
    Byte = (UCHAR)Best;
    AppendBytes(Raw, &Byte, 1);
    for (i = 0; i < Stride; i++)
    {
        Byte = (UCHAR)(Row[i] - PredictByte(Best, Row, Up, i, Step));
        AppendBytes(Raw, &Byte, 1);
    }
}

/** Writes an image as a PNG file with 8 bits per channel. */
VOID
EncodePng(
    _In_ PCIMAGE Image,
    _Out_ PBUFFER File)
{
    ULONG Step = Image->HasAlpha ? 4 : 3;
    SIZE_T Stride = (SIZE_T)Image->Width * Step;
    PUCHAR Row = Allocate(Stride);
    PUCHAR Up = Allocate(Stride);
    BUFFER Raw = { 0 };
    UCHAR Header[13] = { 0 };
    PUCHAR Packed;
    z_stream Stream;
    uLong Bound;
    ULONG X, Y;

    for (Y = 0; Y < Image->Height; Y++)
    {
        const UCHAR *Pixel = Image->Pixels + (SIZE_T)Y * Image->Width * 4;
        PUCHAR Swap;

        for (X = 0; X < Image->Width; X++)
            memcpy(Row + (SIZE_T)X * Step, Pixel + (SIZE_T)X * 4, Step);
        AppendFilteredRow(&Raw, Row, Y ? Up : NULL, Stride, Step);
        Swap = Up;
        Up = Row;
        Row = Swap;
    }

    memset(&Stream, 0, sizeof(Stream));
    Stream.zalloc = ZlibAllocate;
    Stream.zfree = ZlibFree;
    if (deflateInit(&Stream, Z_BEST_COMPRESSION) != Z_OK)
        Fail(NULL, "cannot start zlib");
    Bound = deflateBound(&Stream, (uLong)Raw.Size);
    Packed = Allocate(Bound);
    Stream.next_in = Raw.Data;
    Stream.avail_in = (uInt)Raw.Size;
    Stream.next_out = Packed;
    Stream.avail_out = (uInt)Bound;
    if (deflate(&Stream, Z_FINISH) != Z_STREAM_END)
        Fail(NULL, "cannot compress an image");
    deflateEnd(&Stream);

    memset(File, 0, sizeof(*File));
    AppendBytes(File, PngSignature, sizeof(PngSignature));
    StoreBigUlong(Header, Image->Width);
    StoreBigUlong(Header + 4, Image->Height);
    Header[8] = 8;
    Header[9] = Image->HasAlpha ? PNG_RGB_ALPHA : PNG_RGB;
    AppendPngChunk(File, "IHDR", Header, sizeof(Header));
    AppendPngChunk(File, "IDAT", Packed, Bound - Stream.avail_out);
    AppendPngChunk(File, "IEND", NULL, 0);
}

/** Writes an image as the data of a bitmap resource, with 32 bits per pixel when it has alpha and 24 otherwise. */
VOID
EncodeDib(
    _In_ PCIMAGE Image,
    _Out_ PBUFFER Dib)
{
    ULONG Step = Image->HasAlpha ? 4 : 3;
    ULONG X, Y;

    memset(Dib, 0, sizeof(*Dib));
    AppendUlong(Dib, BMP_INFO_HEADER_SIZE);
    AppendUlong(Dib, Image->Width);
    AppendUlong(Dib, Image->Height);
    AppendUshort(Dib, 1);
    AppendUshort(Dib, (USHORT)(8 * Step));
    AppendUlong(Dib, BMP_RGB);
    AppendUlong(Dib, (ULONG)ALIGN_UP_TO((SIZE_T)Image->Width * Step, 4) * Image->Height);
    AppendBytes(Dib, NULL, 16);
    for (Y = Image->Height; Y > 0; Y -= 1)
    {
        const UCHAR *Pixel = Image->Pixels + (SIZE_T)(Y - 1) * Image->Width * 4;

        for (X = 0; X < Image->Width; X++, Pixel += 4)
        {
            UCHAR Bytes[4] = { Pixel[2], Pixel[1], Pixel[0], Pixel[3] };

            AppendBytes(Dib, Bytes, Step);
        }
        PadBuffer(Dib, 4);
    }
}

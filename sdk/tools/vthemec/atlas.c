/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: packs the atlas input images of a class into one image
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

/** An image that has to go into the atlas. */
typedef struct _ATLAS_ENTRY
{
    PSTR Path;
    IMAGE Image;
    ULONG X;
    ULONG Y;
} ATLAS_ENTRY, *PATLAS_ENTRY;

/** Taller images first, then wider ones, then by path so the result does not depend on the project order. */
static
int
CompareEntries(
    const VOID *First,
    const VOID *Second)
{
    const ATLAS_ENTRY *A = *(const ATLAS_ENTRY * const *)First;
    const ATLAS_ENTRY *B = *(const ATLAS_ENTRY * const *)Second;

    if (A->Image.Height != B->Image.Height)
        return A->Image.Height > B->Image.Height ? -1 : 1;
    if (A->Image.Width != B->Image.Width)
        return A->Image.Width > B->Image.Width ? -1 : 1;
    return strcmp(A->Path, B->Path);
}

/** Places the entries in rows no wider than Width and returns the height of all rows. */
static
ULONG
PlaceEntries(
    _In_reads_(Count) PATLAS_ENTRY *Entries,
    _In_ ULONG Count,
    _In_ ULONG Width,
    _In_ ULONG Padding,
    _Out_ PULONG UsedWidth)
{
    ULONG X = 0, Y = 0, RowHeight = 0, i;

    *UsedWidth = 0;
    for (i = 0; i < Count; i++)
    {
        PATLAS_ENTRY Entry = Entries[i];

        if (X && X + Entry->Image.Width > Width)
        {
            Y += RowHeight + Padding;
            X = 0;
            RowHeight = 0;
        }
        Entry->X = X;
        Entry->Y = Y;
        if (Entry->Image.Height > RowHeight)
            RowHeight = Entry->Image.Height;
        if (X + Entry->Image.Width > *UsedWidth)
            *UsedWidth = X + Entry->Image.Width;
        X += Entry->Image.Width + Padding;
    }
    return Y + RowHeight;
}

/** Picks the width that gives the smallest atlas, among the image width and powers of two. */
static
ULONG
ChooseWidth(
    _In_reads_(Count) PATLAS_ENTRY *Entries,
    _In_ ULONG Count,
    _In_ ULONG Padding,
    _In_ ULONG Widest)
{
    ULONGLONG BestScore = ~(ULONGLONG)0;
    ULONG Best = Widest;
    ULONG Width = Widest, Next = 1;

    while (Width <= 4096 || Width == Widest)
    {
        ULONG Used;
        ULONG Height = PlaceEntries(Entries, Count, Width, Padding, &Used);
        ULONG Longest = Used > Height ? Used : Height;
        /* A long thin atlas wastes no pixels but can pass the texture size limit */
        ULONGLONG Score = (ULONGLONG)Used * Height + (ULONGLONG)Longest * Longest / 4;

        if (Score < BestScore)
        {
            BestScore = Score;
            Best = Width;
        }
        while (Next <= Width)
            Next *= 2;
        Width = Next;
    }
    return Best;
}

/** Packs the atlas of one class in one variant. */
static
VOID
BuildAtlas(
    _Inout_ PSTYLE_CLASS Class,
    _In_ ULONG Variant)
{
    PATLAS Atlas = &Class->Atlases[Variant];
    PPROPERTY_LIST List = &Class->Properties[Variant];
    PATLAS_ENTRY Entries = Allocate((List->Count + 1) * sizeof(*Entries));
    PATLAS_ENTRY *Sorted = Allocate((List->Count + 1) * sizeof(*Sorted));
    PULONG Uses = Allocate((List->Count + 1) * sizeof(*Uses));
    ULONG Count = 0, Widest = 0, Width, Used, i, j;
    PROPERTY Stream;
    IMAGE Image;

    if (FindStyleProperty(List, 0, 0, SYMBOL_DISKSTREAM))
        Fail(&Atlas->Where, "class %s has both an atlas and a DiskStream", Class->Name);

    for (i = 0; i < List->Count; i++)
    {
        PPROPERTY Property = &List->Items[i];
        BUFFER File;
        PSTR Path;

        if (Property->Symbol != SYMBOL_ATLASINPUTIMAGE)
            continue;
        if (FindStyleProperty(List, Property->Part, Property->State, SYMBOL_ATLASRECT))
            Fail(&Property->Where, "the atlas computes AtlasRect, it cannot be given here");
        Path = JoinPath(GetFolder(Property->Where.File), Property->Text);
        for (j = 0; j < Count && strcmp(Entries[j].Path, Path); j++);
        if (j == Count)
        {
            LoadFile(&Property->Where, Path, &File);
            Entries[j].Path = Path;
            DecodeImage(&Property->Where, Path, &File, &Entries[j].Image);
            if (Entries[j].Image.Width > Widest)
                Widest = Entries[j].Image.Width;
            Count++;
        }
        Uses[i] = j;
    }
    if (!Count)
        Fail(&Atlas->Where, "class %s has an atlas but no AtlasInputImage", Class->Name);

    for (i = 0; i < Count; i++)
        Sorted[i] = &Entries[i];
    qsort(Sorted, Count, sizeof(*Sorted), CompareEntries);
    if (Atlas->MaximumWidth && Atlas->MaximumWidth < Widest)
    {
        Fail(&Atlas->Where, "the widest image has %u pixels, the atlas only %u", (unsigned int)Widest,
             (unsigned int)Atlas->MaximumWidth);
    }
    Width = Atlas->MaximumWidth ? Atlas->MaximumWidth : ChooseWidth(Sorted, Count, Atlas->Padding, Widest);

    memset(&Image, 0, sizeof(Image));
    Image.Height = PlaceEntries(Sorted, Count, Width, Atlas->Padding, &Used);
    Image.Width = Used;
    Image.HasAlpha = TRUE;
    Image.Pixels = Allocate((SIZE_T)Image.Width * Image.Height * 4);
    for (i = 0; i < Count; i++)
    {
        for (j = 0; j < Entries[i].Image.Height; j++)
        {
            memcpy(Image.Pixels + 4 * ((SIZE_T)(Entries[i].Y + j) * Image.Width + Entries[i].X),
                   Entries[i].Image.Pixels + 4 * (SIZE_T)j * Entries[i].Image.Width,
                   4 * (SIZE_T)Entries[i].Image.Width);
        }
    }

    for (i = 0; i < List->Count; i++)
    {
        PPROPERTY Property = &List->Items[i];
        PATLAS_ENTRY Entry = &Entries[Uses[i]];

        if (Property->Symbol != SYMBOL_ATLASINPUTIMAGE)
            continue;
        Property->Symbol = SYMBOL_ATLASRECT;
        Property->Type = TYPE_RECT;
        Property->Reference = ReferenceNone;
        Property->ResourceId = 0;
        Property->Text = FormatString("%u, %u, %u, %u", (unsigned int)Entry->X, (unsigned int)Entry->Y,
                                      (unsigned int)(Entry->X + Entry->Image.Width),
                                      (unsigned int)(Entry->Y + Entry->Image.Height));
    }

    memset(&Stream, 0, sizeof(Stream));
    Stream.Where = Atlas->Where;
    Stream.Symbol = SYMBOL_DISKSTREAM;
    Stream.Type = TYPE_DISKSTREAM;
    Stream.Reference = ReferenceStream;
    Stream.ResourceId = Atlas->ResourceId;
    Stream.Text = FormatString("the atlas of %s", Class->Name);
    Stream.Data = Allocate(sizeof(*Stream.Data));
    EncodePng(&Image, Stream.Data);
    AddProperty(List, &Stream);
}

/** Replaces the AtlasInputImage values of every class with an atlas element. */
VOID
BuildAtlases(
    _Inout_ PSTYLE Style)
{
    ULONG i, j;

    for (i = 0; i < Style->ClassCount; i++)
    {
        for (j = 0; j < Style->VariantCount; j++)
        {
            if (Style->Classes[i].Atlases[j].IsPresent)
                BuildAtlas(&Style->Classes[i], j);
        }
    }
}

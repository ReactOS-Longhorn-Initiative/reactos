/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: the in-memory style every reader fills and every writer uses
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

/** Creates an empty style with the default settings. */
_Ret_notnull_
PSTYLE
CreateStyle(
    _In_z_ PCSTR Path)
{
    PSTYLE Style = Allocate(sizeof(*Style));

    Style->Path = CopyString(Path);
    Style->Target = TARGET_WIN10;
    Style->Language = DEFAULT_LANGUAGE;
    Style->HasColorDepth = TRUE;
    Style->ColorDepth = DEFAULT_COLOR_DEPTH;
    Style->HasClassRanges = TRUE;
    return Style;
}

/** Adds a variant. Variants have to be known before the first class. */
VOID
AddVariant(
    _Inout_ PSTYLE Style,
    _In_z_ PCSTR Name,
    _In_z_ PCSTR Size,
    _In_z_ PCSTR Color)
{
    PSTYLE_VARIANT Variant;
    PSTYLE_VARIANT Variants = Allocate((Style->VariantCount + 1) * sizeof(*Variants));

    if (Style->VariantCount)
        memcpy(Variants, Style->Variants, Style->VariantCount * sizeof(*Variants));
    Style->Variants = Variants;
    Variant = &Variants[Style->VariantCount++];
    Variant->Name = CopyString(Name);
    Variant->Size = CopyString(Size);
    Variant->Color = CopyString(Color);
}

/**
 * Adds a documentation, size or color entry.
 *
 * @param Prefix  ROOT_CLASS, SIZE_PREFIX or COLOR_PREFIX.
 * @param Name    Name of the size or color, empty for the documentation.
 */
_Ret_notnull_
PSTYLE_DOCUMENT
AddDocument(
    _Inout_ PSTYLE Style,
    _In_opt_ PCLOCATION Where,
    _In_z_ PCSTR Prefix,
    _In_z_ PCSTR Name)
{
    PSTYLE_DOCUMENT Documents = Allocate((Style->DocumentCount + 1) * sizeof(*Documents));
    PSTR ClassName = FormatString("%s%s", Prefix, Name);
    ULONG i;

    for (i = 0; i < Style->DocumentCount; i++)
    {
        if (!CompareNoCase(Style->Documents[i].ClassName, ClassName))
            Fail(Where, "%s is defined twice", ClassName);
        Documents[i] = Style->Documents[i];
    }
    Style->Documents = Documents;
    Documents[Style->DocumentCount].ClassName = ClassName;
    return &Documents[Style->DocumentCount++];
}

PSTYLE_CLASS
FindClass(
    _In_ PCSTYLE Style,
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < Style->ClassCount; i++)
    {
        if (!CompareNoCase(Style->Classes[i].Name, Name))
            return &Style->Classes[i];
    }
    return NULL;
}

/** Returns the class with a name, and creates it on first use. */
_Ret_notnull_
PSTYLE_CLASS
AddClass(
    _Inout_ PSTYLE Style,
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Name,
    _In_opt_z_ PCSTR Base,
    _In_ BOOLEAN IsImmersive)
{
    PSTYLE_CLASS Class = FindClass(Style, Name);

    if (Class)
        return Class;
    if (!*Name)
        Fail(Where, "class without a name");
    if (!CompareNoCase(Name, ROOT_CLASS) || StartsWithNoCase(Name, SIZE_PREFIX) ||
        StartsWithNoCase(Name, COLOR_PREFIX))
    {
        Fail(Where, "%s is a reserved class name", Name);
    }

    Style->Classes = GrowArray(Style->Classes, Style->ClassCount, &Style->ClassCapacity,
                               sizeof(*Style->Classes));
    Class = &Style->Classes[Style->ClassCount++];
    Class->Where = *Where;
    Class->Name = CopyString(Name);
    Class->Base = Base ? CopyString(Base) : NULL;
    Class->IsImmersive = IsImmersive;
    Class->Properties = Allocate(Style->VariantCount * sizeof(*Class->Properties));
    Class->Atlases = Allocate(Style->VariantCount * sizeof(*Class->Atlases));
    return Class;
}

/** Appends a property and returns the stored copy, valid until the next call. */
_Ret_notnull_
PPROPERTY
AddProperty(
    _Inout_ PPROPERTY_LIST List,
    _In_ PCPROPERTY Property)
{
    List->Items = GrowArray(List->Items, List->Count, &List->Capacity, sizeof(*List->Items));
    List->Items[List->Count] = *Property;
    return &List->Items[List->Count++];
}

PPROPERTY
FindStyleProperty(
    _In_ PCPROPERTY_LIST List,
    _In_ LONG Part,
    _In_ LONG State,
    _In_ LONG Symbol)
{
    ULONG i;

    for (i = 0; i < List->Count; i++)
    {
        PPROPERTY Property = &List->Items[i];

        if (Property->Part == Part && Property->State == State && Property->Symbol == Symbol)
            return Property;
    }
    return NULL;
}

/** TRUE for the storyboards and timing functions that go to the animation map. */
BOOLEAN
IsAnimationProperty(
    _In_ PCPROPERTY Property)
{
    return Property->Symbol == SYMBOL_ANIMATION || Property->Symbol == SYMBOL_TIMINGFUNCTION;
}

/** Fills in the default variant, and the size and color lists the variants imply. */
VOID
CompleteVariants(
    _Inout_ PSTYLE Style)
{
    LOCATION Where = { Style->Path, 0 };
    ULONG i, j;

    if (!Style->VariantCount)
        AddVariant(Style, "Normal", "NormalSize", "NormalColor");
    for (i = 0; i < Style->VariantCount; i++)
    {
        PSTYLE_VARIANT Variant = &Style->Variants[i];

        for (j = 0; j < i; j++)
        {
            if (!CompareNoCase(Style->Variants[j].Name, Variant->Name))
                Fail(&Where, "variant %s is defined twice", Variant->Name);
        }
        if (!ContainsString(&Style->Sizes, Variant->Size))
            AddString(&Style->Sizes, Variant->Size);
        if (!ContainsString(&Style->Colors, Variant->Color))
            AddString(&Style->Colors, Variant->Color);
    }
}

VOID
InitializeStoryboard(
    _Out_ PSTORYBOARD Storyboard)
{
    memset(Storyboard, 0, sizeof(*Storyboard));
    Storyboard->StaggerCap = 10000;
    Storyboard->StaggerFactor = 1.0f;
    Storyboard->Property257 = 1;
    Storyboard->Perspective = 1000.0f;
}

_Ret_notnull_
PVERSION_INFO
CreateVersionInfo(VOID)
{
    PVERSION_INFO Version = Allocate(sizeof(*Version));

    Version->FileFlagsMask = 0x3F;
    Version->FileOs = 0x40004;
    Version->FileType = 2;
    return Version;
}

_Ret_notnull_
PVERSION_BLOCK
AddVersionBlock(
    _Inout_ PVERSION_INFO Version,
    _In_z_ PCSTR Name)
{
    PVERSION_BLOCK Blocks = Allocate((Version->BlockCount + 1) * sizeof(*Blocks));

    if (Version->BlockCount)
        memcpy(Blocks, Version->Blocks, Version->BlockCount * sizeof(*Blocks));
    Version->Blocks = Blocks;
    Blocks[Version->BlockCount].Name = CopyString(Name);
    return &Blocks[Version->BlockCount++];
}

VOID
AddVersionString(
    _Inout_ PVERSION_BLOCK Block,
    _In_z_ PCSTR Name,
    _In_z_ PCSTR Value)
{
    PVERSION_STRING Strings = Allocate((Block->Count + 1) * sizeof(*Strings));

    if (Block->Count)
        memcpy(Strings, Block->Strings, Block->Count * sizeof(*Strings));
    Block->Strings = Strings;
    Strings[Block->Count].Name = CopyString(Name);
    Strings[Block->Count++].Value = CopyString(Value);
}

/** Reads a version of the form a.b.c.d. */
VOID
ParseVersionNumber(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _Out_writes_(4) PUSHORT Version)
{
    PCSTR Cursor = Text;
    ULONG i;

    for (i = 0; i < 4; i++)
    {
        PSTR End;
        unsigned long Value = strtoul(Cursor, &End, 10);

        if (*Cursor < '0' || *Cursor > '9' || Value > 0xFFFF || *End != (i < 3 ? '.' : ANSI_NULL))
            Fail(Where, "version %s is not of the form a.b.c.d", Text);
        Version[i] = (USHORT)Value;
        Cursor = End + 1;
    }
}

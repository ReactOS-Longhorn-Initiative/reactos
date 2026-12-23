/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: compiler for the format of Windows XP and Server 2003
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define FORMAT_VERSION          3
#define COLOR_NAME_STRINGS      1000
#define COLOR_TIP_STRINGS       2000
#define SIZE_NAME_STRINGS       3000
#define SIZE_TIP_STRINGS        4000
#define DOCUMENT_STRINGS        5000
#define MAX_BASE_DEPTH          32

/** An image and the name its bitmap resource got. */
typedef struct _XP_IMAGE
{
    PCSTR Path;
    PSTR IniPath;
} XP_IMAGE, *PXP_IMAGE;

typedef struct _XP_COMPILER
{
    PCSTYLE Style;
    PRESOURCE_SET Resources;
    PXP_IMAGE Images;
    ULONG ImageCount;
    ULONG ImageCapacity;
    STRING_LIST Sizes;          /**< Only the sizes and colors a variant uses */
    STRING_LIST Colors;
    STRING_LIST Skipped;        /**< Names already reported */
    ULONG SkippedCount;
} XP_COMPILER, *PXP_COMPILER;

/** Windows XP finds a bitmap by its path, in uppercase and with separators and dots as underscores. */
static
PSTR
GetBitmapName(
    _In_z_ PCSTR IniPath)
{
    PSTR Name = CopyString(IniPath);
    PSTR Cursor;

    for (Cursor = Name; *Cursor; Cursor++)
    {
        if (*Cursor == '\\' || *Cursor == '/' || *Cursor == '.')
            *Cursor = '_';
        else if (*Cursor >= 'a' && *Cursor <= 'z')
            *Cursor = (CHAR)(*Cursor - 'a' + 'A');
    }
    return Name;
}

/** Turns the path of an image into one the INI file can hold, ending in .bmp. */
static
PSTR
GetIniPath(
    _In_ const XP_COMPILER *Compiler,
    _In_z_ PCSTR Path)
{
    PSTR Relative = GetRelativePath(GetFolder(Compiler->Style->Path), Path);
    PSTR Dot, Cursor;
    PSTR Result;
    ULONG Number, i;

    while (!strncmp(Relative, "../", 3))
        Relative += 3;
    /* A path on another drive stays absolute, which has no place in the style */
    if (*Relative == '/' || strchr(Relative, ':'))
        Relative = CopyString(GetFileName(Relative));
    Dot = strrchr(Relative, '.');
    if (Dot && !strchr(Dot, '/'))
        *Dot = ANSI_NULL;
    for (Cursor = Relative; *Cursor; Cursor++)
    {
        if (*Cursor == '/')
            *Cursor = '\\';
        else if (!(*Cursor >= '0' && *Cursor <= '9') && !(*Cursor >= 'A' && *Cursor <= 'Z') &&
                 !(*Cursor >= 'a' && *Cursor <= 'z'))
            *Cursor = '_';
    }

    /* Two paths can end up with one name */
    Result = FormatString("%s.bmp", Relative);
    for (Number = 2; ; Number++)
    {
        PSTR Name = GetBitmapName(Result);

        for (i = 0; i < Compiler->ImageCount; i++)
        {
            if (!strcmp(GetBitmapName(Compiler->Images[i].IniPath), Name))
                break;
        }
        if (i == Compiler->ImageCount)
            return Result;
        Result = FormatString("%s_%u.bmp", Relative, (unsigned int)Number);
    }
}

/** Adds the bitmap of an image property on first use and returns its path for the INI file. */
static
PSTR
UseImage(
    _Inout_ PXP_COMPILER Compiler,
    _In_ PCPROPERTY Property)
{
    PXP_IMAGE Item;
    PRESOURCE Resource;
    BUFFER File;
    ULONG i;

    for (i = 0; i < Compiler->ImageCount; i++)
    {
        if (!strcmp(Compiler->Images[i].Path, Property->Text))
            return Compiler->Images[i].IniPath;
    }

    if (Property->Data)
        File = *Property->Data;
    else
        LoadFile(&Property->Where, Property->Text, &File);
    Compiler->Images = GrowArray(Compiler->Images, Compiler->ImageCount, &Compiler->ImageCapacity,
                                 sizeof(*Compiler->Images));
    Item = &Compiler->Images[Compiler->ImageCount];
    Item->Path = Property->Text;
    Item->IniPath = GetIniPath(Compiler, Property->Text);
    Compiler->ImageCount++;

    Resource = AddResource(Compiler->Resources, NULL, RESOURCE_BITMAP, GetBitmapName(Item->IniPath), 0);
    if (File.Size > 54 && !memcmp(File.Data, "BM", 2))
    {
        /* A bitmap resource is the file without its header */
        AppendBytes(&Resource->Data, File.Data + 14, File.Size - 14);
    }
    else
    {
        IMAGE Image;

        DecodeImage(&Property->Where, Property->Text, &File, &Image);
        EncodeDib(&Image, &Resource->Data);
    }
    return Item->IniPath;
}

/** Counts something Windows XP has no name for, and names it in a warning the first time. */
static
VOID
Skip(
    _Inout_ PXP_COMPILER Compiler,
    _In_ PCLOCATION Where,
    _In_z_ PCSTR What)
{
    Compiler->SkippedCount++;
    if (ContainsString(&Compiler->Skipped, What))
        return;
    AddString(&Compiler->Skipped, What);
    Warn(Where, "Windows XP has no %s, it is left out", What);
}

/** Drops the Quality field, which the XP font parser would take for a face or style. */
static
PSTR
GetXpFont(
    _In_z_ PCSTR Text)
{
    BUFFER Buffer = { 0 };

    while (*Text)
    {
        SIZE_T Length = strcspn(Text, ",");
        PSTR Field = TrimCopy(CopyRange(Text, Length));

        if (!StartsWithNoCase(Field, "Quality:"))
            AppendFormat(&Buffer, "%s%s", Buffer.Size ? ", " : "", Field);
        Text += Length;
        if (*Text)
            Text++;
    }
    AppendBytes(&Buffer, NULL, 1);
    return (PSTR)Buffer.Data;
}

/** Formats a value the way the INI parser reads it, or returns NULL when it cannot. */
static
PSTR
GetIniValue(
    _Inout_ PXP_COMPILER Compiler,
    _In_ PCPROPERTY Property)
{
    RECORD_VIEW View = { 0 };
    BUFFER Data = { 0 };
    PSTR Text;

    if (Property->Reference == ReferenceImage)
        return Property->Type == TYPE_FILENAME ? UseImage(Compiler, Property) : NULL;
    if (Property->Reference == ReferenceStream)
        return NULL;

    switch (Property->Type)
    {
        case TYPE_FONT:
            return IsInlineFont(Property->Text) ? NULL : GetXpFont(Property->Text);

        case TYPE_STRING:
        case TYPE_FILENAME:
            return strpbrk(Property->Text, "\r\n") ? NULL : Property->Text;

        case TYPE_ENUM:
        case TYPE_INT:
        case TYPE_SIZE:
        case TYPE_BOOL:
        case TYPE_COLOR:
        case TYPE_MARGINS:
        case TYPE_RECT:
        case TYPE_POSITION:
        case TYPE_INTLIST:
            break;

        default:
            return NULL;
    }

    EncodeValue(Property, &Data);
    if (Property->Type == TYPE_COLOR)
        return FormatString("%u %u %u", Data.Data[0], Data.Data[1], Data.Data[2]);
    View.Symbol = Property->Symbol;
    View.Type = Property->Type;
    View.Length = (ULONG)Data.Size;
    View.Data = Data.Data;
    return DecodeValue(&View, &Text) ? NULL : Text;
}

/** TRUE when Windows XP knows any part of a class. */
static
BOOLEAN
HasXpParts(
    _In_opt_ PCSCHEMA_CLASS Schema)
{
    ULONG i;

    for (i = 0; Schema && i < Schema->NameCount; i++)
    {
        if (Schema->Names[i].Flags & NAME_IN_XP)
            return TRUE;
    }
    return FALSE;
}

/** Appends the properties of one part and state as a section. */
static
VOID
WriteSection(
    _Inout_ PXP_COMPILER Compiler,
    _In_ const STYLE_CLASS *Class,
    _In_ PCPROPERTY_LIST List,
    _In_ LONG Part,
    _In_ LONG State,
    _Inout_ PBUFFER Ini)
{
    PCSCHEMA_CLASS Schema = FindSchemaClass(Class->Name);
    BUFFER Section = { 0 };
    PCSTR Name;
    ULONG i;

    AppendFormat(&Section, "%s", Class->Name);
    if (Part)
    {
        Name = Schema ? GetSchemaName(Schema, Part, 0, NAME_IN_XP) : NULL;
        if (!Name)
        {
            Skip(Compiler, &Class->Where, HasXpParts(Schema) ?
                 FormatString("part %d in class %s", (int)Part, Class->Name) :
                 FormatString("names for the parts of class %s", Class->Name));
            return;
        }
        AppendFormat(&Section, ".%s", Name);
    }
    if (State)
    {
        Name = Schema ? GetSchemaName(Schema, Part, State, NAME_IN_XP) : NULL;
        if (!Name)
        {
            Skip(Compiler, &Class->Where,
                 FormatString("state %d in part %d of class %s", (int)State, (int)Part, Class->Name));
            return;
        }
        AppendFormat(&Section, "(%s)", Name);
    }

    AppendFormat(Ini, "[%.*s]\r\n", (int)Section.Size, (PCSTR)Section.Data);
    for (i = 0; i < List->Count; i++)
    {
        PCPROPERTY Property = &List->Items[i];
        PCSCHEMA_PROPERTY Symbol;
        PSTR Value;

        if (Property->Part != Part || Property->State != State)
            continue;
        Symbol = FindProperty(Property->Symbol);
        if (!Symbol || !Symbol->IsInXp)
        {
            Skip(Compiler, &Property->Where, FormatString("property %s", GetSymbolName(Property->Symbol)));
            continue;
        }
        Value = GetIniValue(Compiler, Property);
        if (!Value)
        {
            Skip(Compiler, &Property->Where, FormatString("%s value for %s", GetTypeName(Property->Type), Symbol->Name));
            continue;
        }
        AppendFormat(Ini, "%s = %s\r\n", Symbol->Name, Value);
    }
    AppendFormat(Ini, "\r\n");
}

/**
 * Collects the properties of a class together with the ones of its base classes.
 *
 * Windows XP has no base classes, it only falls back from App::Class to Class.
 */
static
VOID
MergeBases(
    _In_ PCSTYLE Style,
    _In_ const STYLE_CLASS *Class,
    _In_ ULONG Variant,
    _Out_ PPROPERTY_LIST Merged)
{
    ULONG Depth, i;

    memset(Merged, 0, sizeof(*Merged));
    for (Depth = 0; Class; Depth++)
    {
        PCPROPERTY_LIST List = &Class->Properties[Variant];
        PCSTR Suffix;

        if (Depth > MAX_BASE_DEPTH)
            Fail(&Class->Where, "the base classes of %s form a circle", Class->Name);
        for (i = 0; i < List->Count; i++)
        {
            PCPROPERTY Property = &List->Items[i];

            if (!FindStyleProperty(Merged, Property->Part, Property->State, Property->Symbol))
                AddProperty(Merged, Property);
        }
        if (!Class->Base)
            break;
        Suffix = strstr(Class->Name, "::");
        if (Suffix && !CompareNoCase(Suffix + 2, Class->Base))
            break;
        Class = FindClass(Style, Class->Base);
    }
}

static
VOID
WriteClassSections(
    _Inout_ PXP_COMPILER Compiler,
    _In_ const STYLE_CLASS *Class,
    _In_ ULONG Variant,
    _Inout_ PBUFFER Ini)
{
    PROPERTY_LIST List;
    ULONG i, j;

    MergeBases(Compiler->Style, Class, Variant, &List);
    for (i = 0; i < List.Count; i++)
    {
        for (j = 0; j < i; j++)
        {
            if (List.Items[j].Part == List.Items[i].Part && List.Items[j].State == List.Items[i].State)
                break;
        }
        if (j == i)
            WriteSection(Compiler, Class, &List, List.Items[i].Part, List.Items[i].State, Ini);
    }
}

/* The variant tables */

/** Returns the resource name of a variant's INI file. */
static
PSTR
GetIniName(
    _In_ const STYLE_VARIANT *Variant)
{
    PSTR Name = FormatString("%s_INI", Variant->Name);
    PSTR Cursor;

    for (Cursor = Name; *Cursor; Cursor++)
    {
        if (*Cursor >= 'a' && *Cursor <= 'z')
            *Cursor = (CHAR)(*Cursor - 'a' + 'A');
        else if (!(*Cursor >= 'A' && *Cursor <= 'Z') && !(*Cursor >= '0' && *Cursor <= '9'))
            *Cursor = '_';
    }
    return Name;
}

static
const STYLE_VARIANT *
FindVariant(
    _In_ PCSTYLE Style,
    _In_z_ PCSTR Size,
    _In_z_ PCSTR Color)
{
    ULONG i;

    for (i = 0; i < Style->VariantCount; i++)
    {
        if (!strcmp(Style->Variants[i].Size, Size) && !strcmp(Style->Variants[i].Color, Color))
            return &Style->Variants[i];
    }
    return NULL;
}

static
VOID
AddNameList(
    _Inout_ PRESOURCE_SET Resources,
    _In_z_ PCSTR TypeName,
    _In_ PCSTRING_LIST Names)
{
    PBUFFER Data = &AddResource(Resources, TypeName, 0, NULL, 1)->Data;
    ULONG i;

    for (i = 0; i < Names->Count; i++)
        AppendUtf16Z(Data, Names->Items[i]);
    AppendUshort(Data, 0);
}

/** Adds the tables that lead from a color and size to the INI file. */
static
VOID
AddVariantTables(
    _Inout_ PXP_COMPILER Compiler)
{
    PCSTYLE Style = Compiler->Style;
    LOCATION Where = { Style->Path, 0 };
    STRING_LIST Files = { 0 };
    PBUFFER Data;
    ULONG i, j;

    for (i = 0; i < Style->VariantCount; i++)
    {
        if (!ContainsString(&Compiler->Sizes, Style->Variants[i].Size))
            AddString(&Compiler->Sizes, Style->Variants[i].Size);
        if (!ContainsString(&Compiler->Colors, Style->Variants[i].Color))
            AddString(&Compiler->Colors, Style->Variants[i].Color);
    }
    for (i = 0; i < Compiler->Colors.Count; i++)
    {
        for (j = 0; j < Compiler->Sizes.Count; j++)
        {
            const STYLE_VARIANT *Variant = FindVariant(Style, Compiler->Sizes.Items[j], Compiler->Colors.Items[i]);

            if (!Variant)
            {
                Fail(&Where, "Windows XP needs a variant for every size and color, %s with %s is missing",
                     Compiler->Sizes.Items[j], Compiler->Colors.Items[i]);
            }
            AddString(&Files, GetIniName(Variant));
        }
    }
    if (Files.Count != Style->VariantCount)
        Fail(&Where, "two variants have the same size and color");

    AddNameList(Compiler->Resources, "SIZENAMES", &Compiler->Sizes);
    AddNameList(Compiler->Resources, "COLORNAMES", &Compiler->Colors);
    AddNameList(Compiler->Resources, "FILERESNAMES", &Files);

    Data = &AddResource(Compiler->Resources, "COMBODATA", 0, "COMBO", 0)->Data;
    AppendUshort(Data, (USHORT)Compiler->Sizes.Count);
    AppendUshort(Data, (USHORT)Compiler->Colors.Count);
    for (i = 0; i < Compiler->Sizes.Count; i++)
    {
        for (j = 0; j < Compiler->Colors.Count; j++)
            AppendUshort(Data, (USHORT)(Compiler->Sizes.Count * j + i));
    }

    Data = &AddResource(Compiler->Resources, "MINDEPTH", 0, NULL, 1)->Data;
    for (i = 0; i < Files.Count; i++)
        AppendUshort(Data, (USHORT)(Style->HasColorDepth ? Style->ColorDepth : DEFAULT_COLOR_DEPTH));
    AppendUshort(Data, 0);
}

/** Adds the display names and tool tips of the sizes or the colors. */
static
VOID
AddVariantStrings(
    _In_ const XP_COMPILER *Compiler,
    _In_ PCSTRING_LIST Names,
    _In_z_ PCSTR Prefix,
    _In_ ULONG NameId,
    _In_ ULONG TipId)
{
    PCSTYLE Style = Compiler->Style;
    ULONG i, j;

    for (i = 0; i < Names->Count; i++)
    {
        PSTR ClassName = FormatString("%s%s", Prefix, Names->Items[i]);
        PCSTR DisplayName = Names->Items[i];
        PCSTR ToolTip = NULL;

        for (j = 0; j < Style->DocumentCount; j++)
        {
            PPROPERTY Property;

            if (CompareNoCase(Style->Documents[j].ClassName, ClassName))
                continue;
            Property = FindStyleProperty(&Style->Documents[j].Properties, 0, 0, SYMBOL_DISPLAYNAME);
            if (Property)
                DisplayName = Property->Text;
            Property = FindStyleProperty(&Style->Documents[j].Properties, 0, 0, SYMBOL_TOOLTIP);
            if (Property)
                ToolTip = Property->Text;
        }
        AddTableString(Compiler->Resources, NameId + i, DisplayName);
        AddTableString(Compiler->Resources, TipId + i, ToolTip ? ToolTip : DisplayName);
    }
}

/**
 * Compiles a style into the resources of the version 3 format, INI text and bitmaps.
 *
 * What Windows XP has no name for is left out with a warning.
 */
VOID
CompileXpStyle(
    _In_ PCSTYLE Style,
    _Out_ PRESOURCE_SET Resources)
{
    XP_COMPILER Compiler = { 0 };
    LOCATION Where = { Style->Path, 0 };
    ULONG i, j;

    memset(Resources, 0, sizeof(*Resources));
    Resources->Language = Style->Language;
    Resources->Version = Style->Version;
    Compiler.Style = Style;
    Compiler.Resources = Resources;

    AppendUshort(&AddResource(Resources, "PACKTHEM_VERSION", 0, NULL, 1)->Data, FORMAT_VERSION);
    AddVariantTables(&Compiler);
    AppendUtf16Z(&AddResource(Resources, "TEXTFILE", 0, "THEMES_INI", 0)->Data, "\r\n");

    for (i = 0; i < Style->VariantCount; i++)
    {
        BUFFER Ini = { 0 };
        PBUFFER Data;

        for (j = 0; j < Style->ClassCount; j++)
            WriteClassSections(&Compiler, &Style->Classes[j], i, &Ini);
        AppendBytes(&Ini, NULL, 1);
        Data = &AddResource(Resources, "TEXTFILE", 0, GetIniName(&Style->Variants[i]), 0)->Data;
        AppendUshort(Data, 0xFEFF);
        AppendUtf16(Data, (PCSTR)Ini.Data);
    }

    AddVariantStrings(&Compiler, &Compiler.Colors, COLOR_PREFIX, COLOR_NAME_STRINGS, COLOR_TIP_STRINGS);
    AddVariantStrings(&Compiler, &Compiler.Sizes, SIZE_PREFIX, SIZE_NAME_STRINGS, SIZE_TIP_STRINGS);
    for (i = 0; i < Style->DocumentCount; i++)
    {
        PCPROPERTY_LIST List = &Style->Documents[i].Properties;

        if (CompareNoCase(Style->Documents[i].ClassName, ROOT_CLASS))
            continue;
        for (j = 0; j < List->Count; j++)
        {
            LONG Symbol = List->Items[j].Symbol;

            if (Symbol >= SYMBOL_DISPLAYNAME && Symbol <= SYMBOL_DESCRIPTION)
                AddTableString(Resources, DOCUMENT_STRINGS + (Symbol - SYMBOL_DISPLAYNAME), List->Items[j].Text);
        }
    }
    if (Compiler.SkippedCount)
    {
        Warn(&Where, "%u values and sections were left out for Windows XP", (unsigned int)Compiler.SkippedCount);
    }
}

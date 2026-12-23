/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: writer of XML projects
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

typedef struct _PROJECT_WRITER
{
    PCSTYLE Style;
    PCSTR Folder;
    BUFFER Text;
    PUCHAR IsWritten[2];        /**< Images and streams already saved, by id */
} PROJECT_WRITER, *PPROJECT_WRITER;

/** Escapes text so the project reader gives the same characters back. */
static
PSTR
EscapeText(
    _In_z_ PCSTR Text)
{
    BUFFER Buffer = { 0 };

    for (; *Text; Text++)
    {
        switch (*Text)
        {
            case '&':
                AppendFormat(&Buffer, "&amp;");
                break;
            case '<':
                AppendFormat(&Buffer, "&lt;");
                break;
            case '>':
                AppendFormat(&Buffer, "&gt;");
                break;
            case '"':
                AppendFormat(&Buffer, "&quot;");
                break;
            case '$':
                AppendFormat(&Buffer, "$$");
                break;
            default:
                if ((UCHAR)*Text < 0x20)
                    AppendFormat(&Buffer, "&#x%X;", (UCHAR)*Text);
                else
                    AppendBytes(&Buffer, Text, 1);
                break;
        }
    }
    AppendBytes(&Buffer, NULL, 1);
    return (PSTR)Buffer.Data;
}

static
VOID
Indent(
    _Inout_ PPROJECT_WRITER Writer,
    _In_ ULONG Level)
{
    AppendFormat(&Writer->Text, "%*s", (int)(4 * Level), "");
}

static
VOID
WriteStoryboard(
    _Inout_ PPROJECT_WRITER Writer,
    _In_ PCPROPERTY Property,
    _In_ ULONG Level)
{
    PCSTORYBOARD Storyboard = Property->Storyboard;
    PBUFFER Text = &Writer->Text;
    STORYBOARD Default;
    ULONG i, j;

    InitializeStoryboard(&Default);
    Indent(Writer, Level);
    AppendFormat(Text, "<Animation");
    if (Storyboard->Flags)
        AppendFormat(Text, " flags=\"%s\"", FormatFlags(Storyboard->Flags, StoryboardFlags));
    if (Storyboard->StaggerDelay != Default.StaggerDelay || Storyboard->StaggerCap != Default.StaggerCap ||
        Storyboard->StaggerFactor != Default.StaggerFactor)
    {
        AppendFormat(Text, " stagger=\"%u, %u, %s\"", (unsigned int)Storyboard->StaggerDelay,
                     (unsigned int)Storyboard->StaggerCap, FormatFloat(Storyboard->StaggerFactor));
    }
    if (Storyboard->ZOrder != Default.ZOrder)
        AppendFormat(Text, " zorder=\"%d\"", (int)Storyboard->ZOrder);
    if (Storyboard->Property256 != Default.Property256)
        AppendFormat(Text, " property256=\"%d\"", (int)Storyboard->Property256);
    if (Storyboard->Property257 != Default.Property257)
        AppendFormat(Text, " property257=\"%d\"", (int)Storyboard->Property257);
    if (Storyboard->Perspective != Default.Perspective)
        AppendFormat(Text, " perspective=\"%s\"", FormatFloat(Storyboard->Perspective));
    if (Storyboard->Reserved != Default.Reserved)
        AppendFormat(Text, " reserved=\"%d\"", (int)Storyboard->Reserved);
    if (!Storyboard->TransformCount)
    {
        AppendFormat(Text, "/>\n");
        return;
    }

    AppendFormat(Text, ">\n");
    for (i = 0; i < Storyboard->TransformCount; i++)
    {
        PCTRANSFORM Transform = &Storyboard->Transforms[i];

        Indent(Writer, Level + 1);
        AppendFormat(Text, "<%s timing=\"%u\" start=\"%u\" duration=\"%u\"", Transform->Kind->Name,
                     (unsigned int)Transform->Timing, (unsigned int)Transform->Start, (unsigned int)Transform->Duration);
        if (Transform->Flags)
            AppendFormat(Text, " flags=\"%s\"", FormatFlags(Transform->Flags, TransformFlags));
        AppendFormat(Text, ">");
        for (j = 0; j < Transform->Kind->ValueCount; j++)
            AppendFormat(Text, "%s%s", j ? ", " : "", FormatFloat(Transform->Values[j]));
        AppendFormat(Text, "</%s>\n", Transform->Kind->Name);
    }
    Indent(Writer, Level);
    AppendFormat(Text, "</Animation>\n");
}

/** Saves the data of an image or stream below the images folder and returns its path. */
static
PSTR
SaveResourceFile(
    _Inout_ PPROJECT_WRITER Writer,
    _In_ PCPROPERTY Property)
{
    PUCHAR IsWritten = &Writer->IsWritten[Property->Reference == ReferenceStream][Property->ResourceId & 0xFFFF];
    PCSTR Extension = "bin";
    PSTR Path;

    if (Property->Reference == ReferenceImage)
        Extension = Property->Data->Size > 1 && !memcmp(Property->Data->Data, "BM", 2) ? "bmp" : "png";
    Path = FormatString("images/%u.%s", (unsigned int)Property->ResourceId, Extension);
    if (!*IsWritten)
    {
        CreateFolders(FormatString("%s/images", Writer->Folder));
        SaveFile(FormatString("%s/%s", Writer->Folder, Path), Property->Data);
        *IsWritten = TRUE;
    }
    return Path;
}

static
VOID
WriteProperty(
    _Inout_ PPROJECT_WRITER Writer,
    _In_ PCPROPERTY Property,
    _In_ BOOLEAN IsRepeated,
    _In_ ULONG Level)
{
    PCSCHEMA_PROPERTY Schema = FindProperty(Property->Symbol);
    PCSTR Name = Schema ? Schema->Name : "Property";
    PBUFFER Text = &Writer->Text;
    PSTR Value = Property->Text;
    SIZE_T Length;

    if (Property->Storyboard)
    {
        WriteStoryboard(Writer, Property, Level);
        return;
    }

    Indent(Writer, Level);
    AppendFormat(Text, "<%s", Name);
    if (!Schema)
        AppendFormat(Text, " symbol=\"%d\"", (int)Property->Symbol);
    if (!Schema || Schema->Type != Property->Type)
    {
        if (Property->Symbol != SYMBOL_TIMINGFUNCTION)
            AppendFormat(Text, " type=\"%s\"", GetTypeName(Property->Type));
    }
    if (Property->Reference == ReferenceImage || Property->Reference == ReferenceStream)
    {
        if (Property->ResourceId)
            AppendFormat(Text, " id=\"%u\"", (unsigned int)Property->ResourceId);
        Value = SaveResourceFile(Writer, Property);
    }
    else if (Property->Reference == ReferenceString)
    {
        AppendFormat(Text, " stringid=\"%u\"", (unsigned int)Property->ResourceId);
    }
    if (IsRepeated)
        AppendFormat(Text, " repeat=\"true\"");
    Length = strlen(Value);
    if (Length && (IsSpace(Value[0]) || IsSpace(Value[Length - 1])))
        AppendFormat(Text, " xml:space=\"preserve\"");
    AppendFormat(Text, ">%s</%s>\n", EscapeText(Value), Name);
}

/** Writes the properties of one part and state, in their stored order. */
static
VOID
WriteState(
    _Inout_ PPROJECT_WRITER Writer,
    _In_ PCPROPERTY_LIST List,
    _In_ LONG Part,
    _In_ LONG State,
    _In_ ULONG Level)
{
    ULONG i;

    for (i = 0; i < List->Count; i++)
    {
        PCPROPERTY Property = &List->Items[i];

        if (Property->Part == Part && Property->State == State)
        {
            WriteProperty(Writer, Property, FindStyleProperty(List, Part, State, Property->Symbol) != Property,
                          Level);
        }
    }
}

/** Opens a part or state element, by name when the name leads back to the same number. */
static
VOID
OpenNumbered(
    _Inout_ PPROJECT_WRITER Writer,
    _In_opt_ PCSCHEMA_CLASS Schema,
    _In_ LONG Part,
    _In_ LONG State,
    _In_ ULONG Level)
{
    LONG Number = State ? State : Part;
    PCSTR Element = State ? "state" : "part";
    PCSTR Name = Schema ? GetSchemaName(Schema, Part, State, NAME_IN_SDK | NAME_IN_XP) : NULL;

    if (Name && (State ? FindStateByName(Schema, Part, Name) : FindPartByName(Schema, Name)) != Number)
        Name = NULL;
    Indent(Writer, Level);
    if (Name)
        AppendFormat(&Writer->Text, "<%s name=\"%s\">\n", Element, Name);
    else
        AppendFormat(&Writer->Text, "<%s id=\"%d\">\n", Element, (int)Number);
}

static
VOID
CloseElement(
    _Inout_ PPROJECT_WRITER Writer,
    _In_z_ PCSTR Name,
    _In_ ULONG Level)
{
    Indent(Writer, Level);
    AppendFormat(&Writer->Text, "</%s>\n", Name);
}

/** TRUE when an earlier property has the same part, and the same state unless only parts count. */
static
BOOLEAN
IsSeen(
    _In_ PCPROPERTY_LIST List,
    _In_ ULONG Index,
    _In_ BOOLEAN IsPartOnly)
{
    ULONG i;

    for (i = 0; i < Index; i++)
    {
        if (List->Items[i].Part == List->Items[Index].Part &&
            (IsPartOnly || List->Items[i].State == List->Items[Index].State))
        {
            return TRUE;
        }
    }
    return FALSE;
}

static
VOID
WriteClass(
    _Inout_ PPROJECT_WRITER Writer,
    _In_ const STYLE_CLASS *Class,
    _In_ ULONG Variant,
    _In_ ULONG Level)
{
    PCPROPERTY_LIST List = &Class->Properties[Variant];
    PCSCHEMA_CLASS Schema = FindSchemaClass(Class->Name);
    BOOLEAN IsSpecial = !strcmp(Class->Name, "globals") || !strcmp(Class->Name, "sysmetrics");
    ULONG i, j;

    AppendFormat(&Writer->Text, "\n");
    Indent(Writer, Level);
    if (IsSpecial && !Class->Base && !Class->IsImmersive)
    {
        AppendFormat(&Writer->Text, "<%s>\n", Class->Name);
    }
    else
    {
        IsSpecial = FALSE;
        AppendFormat(&Writer->Text, "<class name=\"%s\"", EscapeText(Class->Name));
        if (Class->Base)
            AppendFormat(&Writer->Text, " base=\"%s\"", EscapeText(Class->Base));
        if (Class->IsImmersive)
            AppendFormat(&Writer->Text, " immersive=\"true\"");
        AppendFormat(&Writer->Text, ">\n");
    }

    for (i = 0; i < List->Count; i++)
    {
        LONG Part = List->Items[i].Part;
        ULONG Inner = Level + (Part ? 2 : 1);

        if (IsSeen(List, i, TRUE))
            continue;
        if (Part)
            OpenNumbered(Writer, Schema, Part, 0, Level + 1);
        for (j = i; j < List->Count; j++)
        {
            LONG State = List->Items[j].State;

            if (List->Items[j].Part != Part || IsSeen(List, j, FALSE))
                continue;
            if (State)
                OpenNumbered(Writer, Schema, Part, State, Inner);
            WriteState(Writer, List, Part, State, State ? Inner + 1 : Inner);
            if (State)
                CloseElement(Writer, "state", Inner);
        }
        if (Part)
            CloseElement(Writer, "part", Level + 1);
    }
    CloseElement(Writer, IsSpecial ? Class->Name : "class", Level);
}

static
const STYLE_DOCUMENT *
FindDocument(
    _In_ PCSTYLE Style,
    _In_z_ PCSTR Prefix,
    _In_z_ PCSTR Name)
{
    PSTR ClassName = FormatString("%s%s", Prefix, Name);
    ULONG i;

    for (i = 0; i < Style->DocumentCount; i++)
    {
        if (!CompareNoCase(Style->Documents[i].ClassName, ClassName))
            return &Style->Documents[i];
    }
    return NULL;
}

static
VOID
WriteNames(
    _Inout_ PPROJECT_WRITER Writer,
    _In_ PCSTRING_LIST Names,
    _In_z_ PCSTR Element,
    _In_z_ PCSTR Prefix)
{
    ULONG i;

    for (i = 0; i < Names->Count; i++)
    {
        const STYLE_DOCUMENT *Document = FindDocument(Writer->Style, Prefix, Names->Items[i]);

        Indent(Writer, 1);
        AppendFormat(&Writer->Text, "<%s name=\"%s\"", Element, EscapeText(Names->Items[i]));
        if (!Document)
        {
            AppendFormat(&Writer->Text, "/>\n");
            continue;
        }
        AppendFormat(&Writer->Text, ">\n");
        WriteState(Writer, &Document->Properties, 0, 0, 2);
        CloseElement(Writer, Element, 1);
    }
}

static
VOID
WriteVersion(
    _Inout_ PPROJECT_WRITER Writer)
{
    PCVERSION_INFO Version = Writer->Style->Version;
    PBUFFER Text = &Writer->Text;
    ULONG i, j;

    AppendFormat(Text, "\n    <versioninfo fileversion=\"%u.%u.%u.%u\" productversion=\"%u.%u.%u.%u\"",
                 Version->FileVersion[0], Version->FileVersion[1], Version->FileVersion[2], Version->FileVersion[3],
                 Version->ProductVersion[0], Version->ProductVersion[1], Version->ProductVersion[2],
                 Version->ProductVersion[3]);
    AppendFormat(Text, " fileflagsmask=\"0x%X\" fileflags=\"0x%X\" fileos=\"0x%X\" filetype=\"0x%X\" filesubtype=\"0x%X\"",
                 (unsigned int)Version->FileFlagsMask, (unsigned int)Version->FileFlags, (unsigned int)Version->FileOs,
                 (unsigned int)Version->FileType, (unsigned int)Version->FileSubtype);
    if (Version->FileDate)
    {
        AppendFormat(Text, " filedate=\"0x%X%08X\"", (unsigned int)(Version->FileDate >> 32),
                     (unsigned int)Version->FileDate);
    }
    if (Version->HasTranslation && Version->TranslationCount)
    {
        AppendFormat(Text, " translation=\"");
        for (i = 0; i < Version->TranslationCount; i++)
            AppendFormat(Text, "%s0x%04X", i ? " " : "", Version->Translations[i]);
        AppendFormat(Text, "\"");
    }
    AppendFormat(Text, ">\n");
    for (i = 0; i < Version->BlockCount; i++)
    {
        const VERSION_BLOCK *Block = &Version->Blocks[i];

        AppendFormat(Text, "        <strings block=\"%s\">\n", EscapeText(Block->Name));
        for (j = 0; j < Block->Count; j++)
        {
            AppendFormat(Text, "            <string name=\"%s\">%s</string>\n", EscapeText(Block->Strings[j].Name),
                         EscapeText(Block->Strings[j].Value));
        }
        AppendFormat(Text, "        </strings>\n");
    }
    AppendFormat(Text, "    </versioninfo>\n");
}

/**
 * Writes a style as an XML project.
 *
 * @param Style  Decompiled style to write. Its images and streams go to an images folder.
 * @param Path   Project file to create.
 */
VOID
SaveProject(
    _In_ PCSTYLE Style,
    _In_z_ PCSTR Path)
{
    PROJECT_WRITER Writer = { 0 };
    PBUFFER Text = &Writer.Text;
    const STYLE_DOCUMENT *Document;
    ULONG i, j;

    Writer.Style = Style;
    Writer.Folder = GetFolder(Path);
    Writer.IsWritten[0] = Allocate(0x10000);
    Writer.IsWritten[1] = Allocate(0x10000);
    CreateFolders(Writer.Folder);

    AppendFormat(Text, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<visualstyle language=\"%u\"",
                 (unsigned int)Style->Language);
    if (Style->Machine)
        AppendFormat(Text, " machine=\"%s\"", Style->Machine);
    if (Style->HasColorDepth)
        AppendFormat(Text, " mincolordepth=\"%u\"", (unsigned int)Style->ColorDepth);
    else
        AppendFormat(Text, " mincolordepth=\"none\"");
    AppendFormat(Text, " classranges=\"%s\">\n", Style->HasClassRanges ? "true" : "false");

    Document = FindDocument(Style, ROOT_CLASS, "");
    if (Document)
    {
        AppendFormat(Text, "    <documentation>\n");
        WriteState(&Writer, &Document->Properties, 0, 0, 2);
        AppendFormat(Text, "    </documentation>\n\n");
    }
    WriteNames(&Writer, &Style->Sizes, "size", SIZE_PREFIX);
    WriteNames(&Writer, &Style->Colors, "color", COLOR_PREFIX);
    for (i = 0; i < Style->VariantCount; i++)
    {
        AppendFormat(Text, "    <variant name=\"%s\" size=\"%s\" color=\"%s\"/>\n", EscapeText(Style->Variants[i].Name),
                     EscapeText(Style->Variants[i].Size), EscapeText(Style->Variants[i].Color));
    }
    if (Style->Version)
        WriteVersion(&Writer);

    for (i = 0; i < Style->VariantCount; i++)
    {
        BOOLEAN IsAlone = Style->VariantCount == 1;

        if (!IsAlone)
            AppendFormat(Text, "\n    <if test=\"VARIANT == '%s'\">", EscapeText(Style->Variants[i].Name));
        for (j = 0; j < Style->ClassCount; j++)
        {
            if (Style->Classes[j].Properties[i].Count)
                WriteClass(&Writer, &Style->Classes[j], i, IsAlone ? 1 : 2);
        }
        if (!IsAlone)
            AppendFormat(Text, "    </if>\n");
    }
    AppendFormat(Text, "</visualstyle>\n");
    SaveFile(Path, Text);
}

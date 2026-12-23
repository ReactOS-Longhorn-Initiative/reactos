/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: small XML reader that keeps line numbers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define MAX_DEPTH 64

typedef struct _XML_READER
{
    PCSTR Cursor;
    LOCATION Where;
} XML_READER, *PXML_READER;

static
VOID
Advance(
    _Inout_ PXML_READER Reader,
    _In_ SIZE_T Count)
{
    while (Count && *Reader->Cursor)
    {
        if (*Reader->Cursor == '\n')
            Reader->Where.Line++;
        Reader->Cursor++;
        Count -= 1;
    }
}

static
VOID
SkipSpace(
    _Inout_ PXML_READER Reader)
{
    while (IsSpace(*Reader->Cursor))
        Advance(Reader, 1);
}

static
BOOLEAN
IsAt(
    _In_ const XML_READER *Reader,
    _In_z_ PCSTR Text)
{
    return !strncmp(Reader->Cursor, Text, strlen(Text));
}

/** Moves past the next occurrence of End, which closes the construct that starts here. */
static
VOID
SkipPast(
    _Inout_ PXML_READER Reader,
    _In_z_ PCSTR End,
    _In_z_ PCSTR What)
{
    PCSTR Found = strstr(Reader->Cursor, End);

    if (!Found)
        Fail(&Reader->Where, "%s is not closed", What);
    Advance(Reader, Found - Reader->Cursor + strlen(End));
}

static
BOOLEAN
IsNameCharacter(
    _In_ CHAR Character)
{
    return (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') ||
           (Character >= '0' && Character <= '9') || (Character && strchr("_-.:", Character)) ||
           (Character & 0x80);
}

static
PSTR
ReadName(
    _Inout_ PXML_READER Reader)
{
    PCSTR Start = Reader->Cursor;

    while (IsNameCharacter(*Reader->Cursor))
        Reader->Cursor++;
    if (Reader->Cursor == Start)
        Fail(&Reader->Where, "expected a name");
    return CopyRange(Start, Reader->Cursor - Start);
}

/** Replaces the entity at the cursor. */
static
VOID
ReadEntity(
    _Inout_ PXML_READER Reader,
    _Inout_ PBUFFER Text)
{
    static const struct
    {
        PCSTR Name;
        CHAR Character;
    } Entities[] =
    {
        { "lt", '<' }, { "gt", '>' }, { "amp", '&' }, { "quot", '"' }, { "apos", '\'' }
    };
    PCSTR End = strchr(Reader->Cursor, ';');
    PSTR Name;
    ULONG i;

    if (!End || End - Reader->Cursor > 12)
        Fail(&Reader->Where, "& starts an entity, write &amp; for the character itself");
    Name = CopyRange(Reader->Cursor + 1, End - Reader->Cursor - 1);
    Reader->Cursor = End + 1;

    if (Name[0] == '#')
    {
        BOOLEAN IsHex = Name[1] == 'x';
        PSTR Digits = Name + (IsHex ? 2 : 1);
        PSTR Rest;
        unsigned long Value = strtoul(Digits, &Rest, IsHex ? 16 : 10);

        if (!*Digits || *Rest || !Value || Value > 0x10FFFF)
            Fail(&Reader->Where, "bad character reference &%s;", Name);
        AppendUtf8Character(Text, (ULONG)Value);
        return;
    }

    for (i = 0; i < ARRAYSIZE(Entities); i++)
    {
        if (!strcmp(Entities[i].Name, Name))
        {
            AppendBytes(Text, &Entities[i].Character, 1);
            return;
        }
    }
    Fail(&Reader->Where, "unknown entity &%s;", Name);
}

/** Reads character data up to a stop character. */
static
VOID
ReadText(
    _Inout_ PXML_READER Reader,
    _In_ CHAR Stop,
    _Inout_ PBUFFER Text)
{
    while (*Reader->Cursor && *Reader->Cursor != Stop)
    {
        if (*Reader->Cursor == '&')
        {
            ReadEntity(Reader, Text);
            continue;
        }
        if (*Reader->Cursor != '\r')
            AppendBytes(Text, Reader->Cursor, 1);
        Advance(Reader, 1);
    }
}

static
VOID
ReadAttribute(
    _Inout_ PXML_READER Reader,
    _Inout_ PXML_NODE Node,
    _Inout_ PULONG Capacity)
{
    PXML_ATTRIBUTE Attribute;
    BUFFER Text = { 0 };
    PSTR Name = ReadName(Reader);
    CHAR Quote;

    if (GetAttribute(Node, Name))
        Fail(&Reader->Where, "attribute %s given twice", Name);
    SkipSpace(Reader);
    if (*Reader->Cursor != '=')
        Fail(&Reader->Where, "attribute %s has no value", Name);
    Advance(Reader, 1);
    SkipSpace(Reader);
    Quote = *Reader->Cursor;
    if (Quote != '"' && Quote != '\'')
        Fail(&Reader->Where, "the value of attribute %s needs quotes", Name);
    Advance(Reader, 1);
    ReadText(Reader, Quote, &Text);
    if (*Reader->Cursor != Quote)
        Fail(&Reader->Where, "the value of attribute %s is not closed", Name);
    Advance(Reader, 1);
    AppendBytes(&Text, NULL, 1);

    Node->Attributes = GrowArray(Node->Attributes, Node->AttributeCount, Capacity,
                                 sizeof(*Node->Attributes));
    Attribute = &Node->Attributes[Node->AttributeCount++];
    Attribute->Name = Name;
    Attribute->Value = (PSTR)Text.Data;
}

static
PXML_NODE
ReadElement(
    _Inout_ PXML_READER Reader,
    _In_ ULONG Depth)
{
    PXML_NODE Node = Allocate(sizeof(*Node));
    BUFFER Text = { 0 };
    ULONG Capacity = 0;

    if (Depth > MAX_DEPTH)
        Fail(&Reader->Where, "elements nest too deep");
    Node->Where = Reader->Where;
    Node->Text = "";
    Advance(Reader, 1);
    Node->Name = ReadName(Reader);
    for (;;)
    {
        SkipSpace(Reader);
        if (IsAt(Reader, "/>"))
        {
            Advance(Reader, 2);
            return Node;
        }
        if (*Reader->Cursor == '>')
        {
            Advance(Reader, 1);
            break;
        }
        ReadAttribute(Reader, Node, &Capacity);
    }

    for (;;)
    {
        ReadText(Reader, '<', &Text);
        if (!*Reader->Cursor)
            Fail(&Node->Where, "element %s is not closed", Node->Name);
        if (IsAt(Reader, "<!--"))
        {
            SkipPast(Reader, "-->", "comment");
        }
        else if (IsAt(Reader, "<![CDATA["))
        {
            PCSTR Start;

            Advance(Reader, 9);
            Start = Reader->Cursor;
            SkipPast(Reader, "]]>", "CDATA section");
            AppendBytes(&Text, Start, Reader->Cursor - Start - 3);
        }
        else if (IsAt(Reader, "<?"))
        {
            SkipPast(Reader, "?>", "processing instruction");
        }
        else if (IsAt(Reader, "</"))
        {
            PSTR Name;

            Advance(Reader, 2);
            Name = ReadName(Reader);
            if (strcmp(Name, Node->Name))
            {
                Fail(&Reader->Where, "</%s> closes the element %s opened at line %u", Name, Node->Name,
                     (unsigned int)Node->Where.Line);
            }
            SkipSpace(Reader);
            if (*Reader->Cursor != '>')
                Fail(&Reader->Where, "</%s is not closed", Name);
            Advance(Reader, 1);
            break;
        }
        else
        {
            PXML_NODE Child = ReadElement(Reader, Depth + 1);

            if (Node->LastChild)
                Node->LastChild->Next = Child;
            else
                Node->FirstChild = Child;
            Node->LastChild = Child;
        }
    }

    AppendBytes(&Text, NULL, 1);
    Node->Text = (PSTR)Text.Data;
    return Node;
}

/** Skips declarations, comments and white space around the root element. */
static
VOID
SkipMisc(
    _Inout_ PXML_READER Reader)
{
    for (;;)
    {
        SkipSpace(Reader);
        if (IsAt(Reader, "<!--"))
            SkipPast(Reader, "-->", "comment");
        else if (IsAt(Reader, "<?"))
            SkipPast(Reader, "?>", "processing instruction");
        else if (IsAt(Reader, "<!DOCTYPE"))
            SkipPast(Reader, ">", "DOCTYPE");
        else
            return;
    }
}

/**
 * Reads an XML file in UTF-8, US-ASCII or UTF-16.
 *
 * @param Path  File to read.
 * @return The root element.
 */
_Ret_notnull_
PXML_NODE
ParseXml(
    _In_z_ PCSTR Path)
{
    XML_READER Reader;
    BUFFER File;
    PXML_NODE Root;

    LoadFile(NULL, Path, &File);
    AppendBytes(&File, NULL, 2);
    Reader.Where.File = CopyString(Path);
    Reader.Where.Line = 1;
    Reader.Cursor = (PCSTR)File.Data;
    if (File.Data[0] == 0xFF && File.Data[1] == 0xFE)
        Reader.Cursor = CopyUtf16(File.Data + 2, (File.Size - 4) / 2);
    else if (IsAt(&Reader, "\xEF\xBB\xBF"))
        Reader.Cursor += 3;
    if (!IsValidUtf8(Reader.Cursor))
        Fail(&Reader.Where, "the file is not UTF-8, save it with that encoding");

    SkipMisc(&Reader);
    if (*Reader.Cursor != '<')
        Fail(&Reader.Where, "expected the root element");
    Root = ReadElement(&Reader, 0);
    SkipMisc(&Reader);
    if (*Reader.Cursor)
        Fail(&Reader.Where, "text after the root element");
    return Root;
}

/** Returns the value of an attribute, or NULL. */
PCSTR
GetAttribute(
    _In_ PCXML_NODE Node,
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < Node->AttributeCount; i++)
    {
        if (!strcmp(Node->Attributes[i].Name, Name))
            return Node->Attributes[i].Value;
    }
    return NULL;
}

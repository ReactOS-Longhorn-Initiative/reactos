/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: conversion between value text and property record data
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define TIMING_CUBIC_BEZIER     1
#define TIMING_FUNCTION_SIZE    20

/* A storyboard is a header, its properties, then the transforms, each padded to 8 bytes */
#define STORYBOARD_HEADER_SIZE      16
#define STORYBOARD_PROPERTY_SIZE    40
#define STORYBOARD_FIRST_TRANSFORM  (STORYBOARD_HEADER_SIZE + STORYBOARD_PROPERTY_SIZE)
#define TRANSFORM_HEADER_SIZE       20

/* LOGFONTW members in order: five LONGs, then eight BYTEs, then the face name */
static PCSTR const LogFontFields[] =
{
    "HEIGHT", "WIDTH", "ESCAPEMENT", "ORIENTATION", "WEIGHT", "ITALIC", "UNDERLINE", "STRIKEOUT",
    "CHARSET", "OUTPRECISION", "CLIPPRECISION", "QUALITY", "PITCHANDFAMILY"
};
#define LOGFONT_LONG_FIELDS 5
#define LOGFONT_FACE_OFFSET 28

BOOLEAN
TryParseInteger(
    _In_z_ PCSTR Text,
    _Out_ LONGLONG *Value)
{
    PCSTR Digits = Text;
    PSTR End;
    int Base = 10;

    *Value = 0;
    if (*Digits == '-' || *Digits == '+')
        Digits++;
    if (Digits[0] == '0' && (Digits[1] == 'x' || Digits[1] == 'X'))
    {
        Digits += 2;
        Base = 16;
    }
    if (!*Digits || IsSpace(*Digits) || *Digits == '-' || *Digits == '+')
        return FALSE;
    *Value = strtoll(Digits, &End, Base);
    if (*End || End - Digits > 18)
        return FALSE;
    if (*Text == '-')
        *Value = -*Value;
    return TRUE;
}

/** Reads a decimal or 0x number that fits 32 bits, signed or not. */
LONG
ParseInteger(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text)
{
    LONGLONG Value;

    if (!TryParseInteger(Text, &Value))
        Fail(Where, "\"%s\" is not an integer", Text);
    if (Value < -2147483647LL - 1 || Value > 4294967295LL)
        Fail(Where, "%s does not fit 32 bits", Text);
    return (LONG)(ULONG)Value;
}

FLOAT
ParseFloat(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text)
{
    PSTR End;
    double Value = strtod(Text, &End);

    if (!*Text || *End || Value != Value || Value > 3.4e38 || Value < -3.4e38)
        Fail(Where, "\"%s\" is not a number", Text);
    return (FLOAT)Value;
}

BOOLEAN
ParseBoolean(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text)
{
    if (!CompareNoCase(Text, "true"))
        return TRUE;
    if (CompareNoCase(Text, "false"))
        Fail(Where, "\"%s\" is not true or false", Text);
    return FALSE;
}

/**
 * Splits a value at commas and white space.
 *
 * A misplaced comma gives an empty word, which no number parser accepts.
 */
ULONG
SplitValue(
    _In_z_ PCSTR Text,
    _Out_ PSTRING_LIST Words)
{
    BOOLEAN IsWordNeeded = FALSE;

    memset(Words, 0, sizeof(*Words));
    for (;;)
    {
        SIZE_T Length;

        while (IsSpace(*Text))
            Text++;
        Length = strcspn(Text, ", \t\r\n");
        if (Length || IsWordNeeded || *Text == ',')
            AddString(Words, CopyRange(Text, Length));
        Text += Length;
        while (IsSpace(*Text))
            Text++;
        IsWordNeeded = *Text == ',';
        if (IsWordNeeded)
            Text++;
        else if (!*Text)
            break;
    }
    return Words->Count;
}

/** Reads names and numbers joined by |. */
ULONG
ParseFlags(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _In_ PCSCHEMA_FLAG Flags)
{
    ULONG Value = 0;

    for (;;)
    {
        SIZE_T Length = strcspn(Text, "|");
        PSTR Name = TrimCopy(CopyRange(Text, Length));
        PCSCHEMA_FLAG Flag;

        for (Flag = Flags; Flag->Name && CompareNoCase(Flag->Name, Name); Flag++);
        if (Flag->Name)
            Value |= Flag->Bit;
        else
            Value |= (ULONG)ParseInteger(Where, Name);
        Text += Length;
        if (!*Text)
            return Value;
        Text++;
    }
}

_Ret_z_
PSTR
FormatFlags(
    _In_ ULONG Value,
    _In_ PCSCHEMA_FLAG Flags)
{
    BUFFER Text = { 0 };

    for (; Flags->Name; Flags++)
    {
        if (Value & Flags->Bit)
            AppendFormat(&Text, "%s%s", Text.Size ? "|" : "", Flags->Name);
        Value &= ~Flags->Bit;
    }
    if (Value || !Text.Size)
        AppendFormat(&Text, "%s0x%X", Text.Size ? "|" : "", (unsigned int)Value);
    AppendBytes(&Text, NULL, 1);
    return (PSTR)Text.Data;
}

/* Encoding */

static
VOID
EncodeIntegers(
    _In_ PCPROPERTY Property,
    _In_ ULONG Count,
    _Inout_ PBUFFER Data)
{
    STRING_LIST Words;
    ULONG i;

    if (SplitValue(Property->Text, &Words) != Count)
    {
        Fail(&Property->Where, "%s needs %u numbers, \"%s\" has %u", GetSymbolName(Property->Symbol),
             (unsigned int)Count, Property->Text, (unsigned int)Words.Count);
    }
    for (i = 0; i < Count; i++)
        AppendUlong(Data, (ULONG)ParseInteger(&Property->Where, Words.Items[i]));
}

/** Reads the digits of #RRGGBB or #AARRGGBB. */
static
ULONG
ParseHexColor(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _In_ BOOLEAN IsAlphaNeeded)
{
    SIZE_T Length = strlen(Text + 1);

    if (strspn(Text + 1, "0123456789abcdefABCDEF") != Length || (Length != 8 && (IsAlphaNeeded || Length != 6)))
        Fail(Where, "color %s is not %s#AARRGGBB", Text, IsAlphaNeeded ? "" : "#RRGGBB or ");
    return (ULONG)strtoul(Text + 1, NULL, 16);
}

/** Encodes "#RRGGBB", "#AARRGGBB" or "r g b" as a COLORREF with the extra byte on top. */
static
VOID
EncodeColor(
    _In_ PCPROPERTY Property,
    _Inout_ PBUFFER Data)
{
    STRING_LIST Words;
    ULONG Components[3];
    ULONG i, Value;

    if (Property->Text[0] == '#')
    {
        Value = ParseHexColor(&Property->Where, Property->Text, FALSE);
        AppendUlong(Data, (Value & 0xFF00FF00) | ((Value >> 16) & 0xFF) | ((Value & 0xFF) << 16));
        return;
    }

    if (SplitValue(Property->Text, &Words) != ARRAYSIZE(Components))
        Fail(&Property->Where, "color \"%s\" is not #RRGGBB or three numbers", Property->Text);
    for (i = 0; i < ARRAYSIZE(Components); i++)
    {
        Components[i] = (ULONG)ParseInteger(&Property->Where, Words.Items[i]);
        if (Components[i] > 255)
            Fail(&Property->Where, "color components are 0 to 255");
    }
    AppendUlong(Data, Components[0] | (Components[1] << 8) | (Components[2] << 16));
}

/** TRUE for LOGFONT "face" FIELD=value, a font stored in the record instead of the string table. */
BOOLEAN
IsInlineFont(
    _In_z_ PCSTR Text)
{
    if (!StartsWithNoCase(Text, "LOGFONT"))
        return FALSE;
    Text += 7;
    while (IsSpace(*Text))
        Text++;
    return *Text == '"';
}

static
VOID
EncodeLogFont(
    _In_ PCPROPERTY Property,
    _Inout_ PBUFFER Data)
{
    LONG Values[ARRAYSIZE(LogFontFields)] = { 0 };
    PCSTR Face, End;
    STRING_LIST Words;
    BUFFER Name = { 0 };
    ULONG i, j;

    if (!IsInlineFont(Property->Text))
        Fail(&Property->Where, "\"%s\" is not LOGFONT \"face\" FIELD=value", Property->Text);
    Face = strchr(Property->Text, '"') + 1;
    End = strchr(Face, '"');
    if (!End)
        Fail(&Property->Where, "the face name is not closed");
    if (AppendUtf16(&Name, CopyRange(Face, End - Face)) >= FACE_NAME_LENGTH)
        Fail(&Property->Where, "the face name is longer than %d characters", FACE_NAME_LENGTH - 1);

    SplitValue(End + 1, &Words);
    for (i = 0; i < Words.Count; i++)
    {
        PSTR Value = strchr(Words.Items[i], '=');

        if (!Value)
            Fail(&Property->Where, "\"%s\" is not FIELD=value", Words.Items[i]);
        *Value++ = ANSI_NULL;
        for (j = 0; j < ARRAYSIZE(LogFontFields) && CompareNoCase(LogFontFields[j], Words.Items[i]); j++);
        if (j == ARRAYSIZE(LogFontFields))
            Fail(&Property->Where, "unknown LOGFONT field %s", Words.Items[i]);
        Values[j] = ParseInteger(&Property->Where, Value);
        if (j >= LOGFONT_LONG_FIELDS && (Values[j] < 0 || Values[j] > 255))
            Fail(&Property->Where, "LOGFONT field %s is 0 to 255", Words.Items[i]);
    }

    for (i = 0; i < ARRAYSIZE(LogFontFields); i++)
    {
        if (i < LOGFONT_LONG_FIELDS)
        {
            AppendUlong(Data, (ULONG)Values[i]);
        }
        else
        {
            UCHAR Byte = (UCHAR)Values[i];

            AppendBytes(Data, &Byte, sizeof(Byte));
        }
    }
    AppendBytes(Data, Name.Data, Name.Size);
    AppendBytes(Data, NULL, FACE_NAME_LENGTH * 2 - Name.Size);
}

/** Encodes pairs of #AARRGGBB colors, high contrast names or numbers. */
static
VOID
EncodeSimplifiedImage(
    _In_ PCPROPERTY Property,
    _Inout_ PBUFFER Data)
{
    STRING_LIST Words;
    ULONG i;

    if (!SplitValue(Property->Text, &Words) || Words.Count % 2)
        Fail(&Property->Where, "\"%s\" is not a list of pairs", Property->Text);
    for (i = 0; i < Words.Count; i++)
    {
        LONG Index;

        if (Words.Items[i][0] == '#')
            AppendUlong(Data, ParseHexColor(&Property->Where, Words.Items[i], TRUE));
        else if (FindHighContrastColor(Words.Items[i], &Index))
            AppendUlong(Data, (ULONG)Index);
        else
            AppendUlong(Data, (ULONG)ParseInteger(&Property->Where, Words.Items[i]));
    }
}

static
VOID
EncodeTimingFunction(
    _In_ PCPROPERTY Property,
    _Inout_ PBUFFER Data)
{
    STRING_LIST Words;
    ULONG i;

    if (SplitValue(Property->Text, &Words) != 4)
        Fail(&Property->Where, "a timing function is four numbers, x0 y0 x1 y1");
    AppendUlong(Data, TIMING_CUBIC_BEZIER);
    for (i = 0; i < Words.Count; i++)
        AppendFloat(Data, ParseFloat(&Property->Where, Words.Items[i]));
}

/** Encodes a value that is stored in the record itself. */
VOID
EncodeValue(
    _In_ PCPROPERTY Property,
    _Inout_ PBUFFER Data)
{
    STRING_LIST Words;
    LONG Value;
    ULONG i;

    if (Property->Symbol == SYMBOL_TIMINGFUNCTION)
    {
        EncodeTimingFunction(Property, Data);
        return;
    }

    switch (Property->Type)
    {
        case TYPE_ENUM:
            if (!FindEnumValue(Property->Symbol, Property->Text, &Value))
            {
                LONGLONG Number;

                if (!TryParseInteger(Property->Text, &Number))
                    Fail(&Property->Where, "\"%s\" is not a %s value", Property->Text, GetSymbolName(Property->Symbol));
                Value = ParseInteger(&Property->Where, Property->Text);
            }
            AppendUlong(Data, (ULONG)Value);
            break;

        case TYPE_HCCOLOR:
            if (!FindHighContrastColor(Property->Text, &Value))
                Value = ParseInteger(&Property->Where, Property->Text);
            AppendUlong(Data, (ULONG)Value);
            break;

        case TYPE_BOOL:
            if (!CompareNoCase(Property->Text, "true"))
                Value = 1;
            else if (!CompareNoCase(Property->Text, "false"))
                Value = 0;
            else
                Value = ParseInteger(&Property->Where, Property->Text);
            AppendUlong(Data, (ULONG)Value);
            break;

        case TYPE_INT:
        case TYPE_SIZE:
            EncodeIntegers(Property, 1, Data);
            break;

        case TYPE_POSITION:
            EncodeIntegers(Property, 2, Data);
            break;

        case TYPE_MARGINS:
        case TYPE_RECT:
            EncodeIntegers(Property, 4, Data);
            break;

        case TYPE_COLOR:
            EncodeColor(Property, Data);
            break;

        case TYPE_STRING:
        case TYPE_FILENAME:
            AppendUtf16Z(Data, Property->Text);
            break;

        case TYPE_FONT:
            EncodeLogFont(Property, Data);
            break;

        case TYPE_INTLIST:
            AppendUlong(Data, SplitValue(Property->Text, &Words));
            for (i = 0; i < Words.Count; i++)
                AppendUlong(Data, (ULONG)ParseInteger(&Property->Where, Words.Items[i]));
            break;

        case TYPE_FLOAT:
            AppendFloat(Data, ParseFloat(&Property->Where, Property->Text));
            break;

        case TYPE_FLOATLIST:
            AppendUlong(Data, SplitValue(Property->Text, &Words));
            for (i = 0; i < Words.Count; i++)
                AppendFloat(Data, ParseFloat(&Property->Where, Words.Items[i]));
            break;

        case TYPE_SIMPLIFIEDIMAGETYPE:
            EncodeSimplifiedImage(Property, Data);
            break;

        default:
            Fail(&Property->Where, "%s values cannot be written as text", GetTypeName(Property->Type));
    }
}

VOID
EncodeStoryboard(
    _In_ PCSTORYBOARD Storyboard,
    _Inout_ PBUFFER Data)
{
    ULONG i, j, Total = STORYBOARD_FIRST_TRANSFORM;

    for (i = 0; i < Storyboard->TransformCount; i++)
        Total += (ULONG)ALIGN_UP_TO(TRANSFORM_HEADER_SIZE + 4 * Storyboard->Transforms[i].Kind->ValueCount, 8);

    AppendUlong(Data, Total);
    AppendUlong(Data, STORYBOARD_HEADER_SIZE);
    AppendUlong(Data, STORYBOARD_FIRST_TRANSFORM);
    AppendUlong(Data, 0);
    AppendUlong(Data, Storyboard->Flags);
    AppendUlong(Data, Storyboard->TransformCount);
    AppendUlong(Data, Storyboard->StaggerDelay);
    AppendUlong(Data, Storyboard->StaggerCap);
    AppendFloat(Data, Storyboard->StaggerFactor);
    AppendUlong(Data, (ULONG)Storyboard->ZOrder);
    AppendUlong(Data, (ULONG)Storyboard->Property256);
    AppendUlong(Data, (ULONG)Storyboard->Property257);
    AppendFloat(Data, Storyboard->Perspective);
    AppendUlong(Data, (ULONG)Storyboard->Reserved);

    for (i = 0; i < Storyboard->TransformCount; i++)
    {
        PCTRANSFORM Transform = &Storyboard->Transforms[i];

        AppendUlong(Data, Transform->Kind->Id);
        AppendUlong(Data, Transform->Timing);
        AppendUlong(Data, Transform->Start);
        AppendUlong(Data, Transform->Duration);
        AppendUlong(Data, Transform->Flags);
        for (j = 0; j < Transform->Kind->ValueCount; j++)
            AppendFloat(Data, Transform->Values[j]);
        PadBuffer(Data, 8);
    }
}

/**
 * Returns the length a record gives for a value in the string table.
 *
 * @return The size of the decoded value, or 0 when the type cannot come from a string.
 */
ULONG
GetResourceLength(
    _In_ LONG Symbol,
    _In_ LONG Type,
    _In_z_ PCSTR Text)
{
    BUFFER Buffer = { 0 };

    switch (Type)
    {
        case TYPE_STRING:
        case TYPE_FILENAME:
            if (Symbol == SYMBOL_ATLASINPUTIMAGE)
                return 16;
            return 2 * AppendUtf16Z(&Buffer, Text);

        case TYPE_ENUM:
        case TYPE_INT:
        case TYPE_BOOL:
        case TYPE_COLOR:
        case TYPE_SIZE:
        case TYPE_HCCOLOR:
            return 4;

        case TYPE_POSITION:
            return 8;

        case TYPE_MARGINS:
        case TYPE_RECT:
            return 16;

        case TYPE_FONT:
            return LOGFONT_SIZE;
    }
    return 0;
}

/* Decoding. These return NULL on success and the problem otherwise, so check can go on. */

static
PCSTR
DecodeLogFont(
    _In_ PCRECORD_VIEW Record,
    _Inout_ PBUFFER Text)
{
    const UCHAR *Face = Record->Data + LOGFONT_FACE_OFFSET;
    ULONG Length = 0, i;

    if (Record->Length != LOGFONT_SIZE)
        return FormatString("LOGFONT of %u bytes", (unsigned int)Record->Length);
    while (Length < FACE_NAME_LENGTH && LoadUshort(Face + 2 * Length))
        Length++;
    for (i = Length; i < FACE_NAME_LENGTH; i++)
    {
        if (LoadUshort(Face + 2 * i))
            return "LOGFONT face name has data after its end";
    }
    if (Length == FACE_NAME_LENGTH)
        return "LOGFONT face name is not terminated";

    AppendFormat(Text, "LOGFONT \"%s\"", CopyUtf16(Face, Length));
    for (i = 0; i < ARRAYSIZE(LogFontFields); i++)
    {
        LONG Value;

        if (i < LOGFONT_LONG_FIELDS)
            Value = (LONG)LoadUlong(Record->Data + 4 * i);
        else
            Value = Record->Data[4 * LOGFONT_LONG_FIELDS + i - LOGFONT_LONG_FIELDS];
        if (Value)
            AppendFormat(Text, " %s=%d", LogFontFields[i], (int)Value);
    }
    return NULL;
}

static
PCSTR
DecodeSimplifiedImage(
    _In_ PCRECORD_VIEW Record,
    _Inout_ PBUFFER Text)
{
    ULONG Count = Record->Length / 4;
    BOOLEAN IsNamed = Record->Symbol != SYMBOL_SIMPLIFIEDIMAGE;
    ULONG i;

    if (!Count || Record->Length % 8)
        return FormatString("simplified image of %u bytes", (unsigned int)Record->Length);
    for (i = 0; i < Count; i++)
        IsNamed = IsNamed && GetHighContrastName(LoadUlong(Record->Data + 4 * i));
    for (i = 0; i < Count; i++)
    {
        ULONG Value = LoadUlong(Record->Data + 4 * i);

        if (i)
            AppendFormat(Text, "%s", i % 2 ? " " : ", ");
        if (IsNamed)
            AppendFormat(Text, "%s", GetHighContrastName(Value));
        else if (Record->Symbol == SYMBOL_SIMPLIFIEDIMAGE)
            AppendFormat(Text, "#%08X", (unsigned int)Value);
        else
            AppendFormat(Text, "%d", (int)Value);
    }
    return NULL;
}

/**
 * Turns the data of a record back into value text.
 *
 * @param Record  A record that holds its value.
 * @param Text    Receives the text.
 * @return NULL, or what is wrong with the data.
 */
PCSTR
DecodeValue(
    _In_ PCRECORD_VIEW Record,
    _Out_ PSTR *Text)
{
    const UCHAR *Data = Record->Data;
    BUFFER Buffer = { 0 };
    ULONG Count = 0, Value, i;
    PCSTR Name = NULL;
    PCSTR Problem = NULL;

    *Text = "";
    switch (Record->Type)
    {
        case TYPE_ENUM:
        case TYPE_HCCOLOR:
        case TYPE_BOOL:
        case TYPE_INT:
        case TYPE_SIZE:
        case TYPE_COLOR:
        case TYPE_FLOAT:
            Count = 1;
            break;

        case TYPE_POSITION:
            Count = 2;
            break;

        case TYPE_MARGINS:
        case TYPE_RECT:
            Count = 4;
            break;

        case TYPE_INTLIST:
        case TYPE_FLOATLIST:
            if (Record->Length < 4)
                return "list without a count";
            Count = LoadUlong(Data);
            if (Record->Length % 4 || Count != Record->Length / 4 - 1)
                return FormatString("list count %u does not match %u bytes", (unsigned int)Count, (unsigned int)Record->Length);
            break;
    }
    if (Count && Record->Type != TYPE_INTLIST && Record->Type != TYPE_FLOATLIST && Record->Length != 4 * Count)
        return FormatString("%s of %u bytes", GetTypeName(Record->Type), (unsigned int)Record->Length);
    Value = Count ? LoadUlong(Data) : 0;

    switch (Record->Type)
    {
        case TYPE_ENUM:
        case TYPE_HCCOLOR:
        case TYPE_BOOL:
            if (Record->Type == TYPE_ENUM)
                Name = GetEnumName(Record->Symbol, (LONG)Value);
            else if (Record->Type == TYPE_HCCOLOR)
                Name = GetHighContrastName(Value);
            else if (Value <= 1)
                Name = Value ? "true" : "false";
            if (Name)
                AppendFormat(&Buffer, "%s", Name);
            else
                AppendFormat(&Buffer, "%d", (int)Value);
            break;

        case TYPE_INT:
        case TYPE_SIZE:
        case TYPE_POSITION:
        case TYPE_MARGINS:
        case TYPE_RECT:
            for (i = 0; i < Count; i++)
                AppendFormat(&Buffer, "%s%d", i ? ", " : "", (int)LoadUlong(Data + 4 * i));
            break;

        case TYPE_INTLIST:
            for (i = 0; i < Count; i++)
                AppendFormat(&Buffer, "%s%d", i ? ", " : "", (int)LoadUlong(Data + 4 + 4 * i));
            break;

        case TYPE_COLOR:
            AppendFormat(&Buffer, "#");
            if (Data[3])
                AppendFormat(&Buffer, "%02X", Data[3]);
            AppendFormat(&Buffer, "%02X%02X%02X", Data[0], Data[1], Data[2]);
            break;

        case TYPE_STRING:
        case TYPE_FILENAME:
            if (Record->Length < 2 || Record->Length % 2 || LoadUshort(Data + Record->Length - 2))
                return "string is not terminated";
            for (i = 0; i < Record->Length / 2 - 1; i++)
            {
                if (!LoadUshort(Data + 2 * i))
                    return "string holds a NUL";
            }
            *Text = CopyUtf16(Data, Record->Length / 2 - 1);
            return NULL;

        case TYPE_FONT:
            Problem = DecodeLogFont(Record, &Buffer);
            break;

        case TYPE_FLOAT:
            AppendFormat(&Buffer, "%s", FormatFloat(LoadFloat(Data)));
            break;

        case TYPE_FLOATLIST:
            for (i = 0; i < Count; i++)
                AppendFormat(&Buffer, "%s%s", i ? ", " : "", FormatFloat(LoadFloat(Data + 4 + 4 * i)));
            break;

        case TYPE_SIMPLIFIEDIMAGETYPE:
            Problem = DecodeSimplifiedImage(Record, &Buffer);
            break;

        default:
            return FormatString("type %s cannot be stored in a record", GetTypeName(Record->Type));
    }
    if (Problem)
        return Problem;
    AppendBytes(&Buffer, NULL, 1);
    *Text = (PSTR)Buffer.Data;
    return NULL;
}

PCSTR
DecodeTimingFunction(
    _In_ PCRECORD_VIEW Record,
    _Out_ PSTR *Text)
{
    BUFFER Buffer = { 0 };
    ULONG i;

    *Text = "";
    if (Record->Type != TYPE_CUBICBEZIER || Record->Length != TIMING_FUNCTION_SIZE ||
        LoadUlong(Record->Data) != TIMING_CUBIC_BEZIER)
    {
        return "timing function is not a 20 byte cubic bezier";
    }
    for (i = 1; i <= 4; i++)
        AppendFormat(&Buffer, "%s%s", i > 1 ? ", " : "", FormatFloat(LoadFloat(Record->Data + 4 * i)));
    AppendBytes(&Buffer, NULL, 1);
    *Text = (PSTR)Buffer.Data;
    return NULL;
}

PCSTR
DecodeStoryboard(
    _In_ PCRECORD_VIEW Record,
    _Out_ PSTORYBOARD *Storyboard)
{
    const UCHAR *Data = Record->Data;
    PSTORYBOARD Result = Allocate(sizeof(*Result));
    ULONG Position = STORYBOARD_FIRST_TRANSFORM;
    ULONG i, j;

    *Storyboard = Result;
    if (Record->Type != TYPE_STORYBOARD || Record->Length < STORYBOARD_FIRST_TRANSFORM)
        return "storyboard too short";
    if (LoadUlong(Data) != Record->Length || LoadUlong(Data + 4) != STORYBOARD_HEADER_SIZE ||
        LoadUlong(Data + 8) != STORYBOARD_FIRST_TRANSFORM || LoadUlong(Data + 12))
    {
        return "storyboard header is not the usual layout";
    }

    Result->Flags = LoadUlong(Data + 16);
    Result->TransformCount = LoadUlong(Data + 20);
    Result->StaggerDelay = LoadUlong(Data + 24);
    Result->StaggerCap = LoadUlong(Data + 28);
    Result->StaggerFactor = LoadFloat(Data + 32);
    Result->ZOrder = (LONG)LoadUlong(Data + 36);
    Result->Property256 = (LONG)LoadUlong(Data + 40);
    Result->Property257 = (LONG)LoadUlong(Data + 44);
    Result->Perspective = LoadFloat(Data + 48);
    Result->Reserved = (LONG)LoadUlong(Data + 52);
    if (Result->TransformCount > Record->Length / TRANSFORM_HEADER_SIZE)
        return "transform past the storyboard end";

    Result->Transforms = Allocate(Result->TransformCount * sizeof(*Result->Transforms));
    for (i = 0; i < Result->TransformCount; i++)
    {
        PTRANSFORM Transform = &Result->Transforms[i];
        const UCHAR *Entry = Data + Position;
        ULONG Size, Stride;

        if (Record->Length - Position < TRANSFORM_HEADER_SIZE)
            return "transform past the storyboard end";
        Transform->Kind = FindTransform(LoadUlong(Entry));
        if (!Transform->Kind)
            return FormatString("transform type %u is unknown", (unsigned int)LoadUlong(Entry));
        Size = TRANSFORM_HEADER_SIZE + 4 * Transform->Kind->ValueCount;
        Stride = (ULONG)ALIGN_UP_TO(Size, 8);
        if (Record->Length - Position < Stride)
            return "transform past the storyboard end";
        for (j = Size; j < Stride; j++)
        {
            if (Entry[j])
                return "transform padding is not zero";
        }
        Transform->Timing = LoadUlong(Entry + 4);
        Transform->Start = LoadUlong(Entry + 8);
        Transform->Duration = LoadUlong(Entry + 12);
        Transform->Flags = LoadUlong(Entry + 16);
        for (j = 0; j < Transform->Kind->ValueCount; j++)
            Transform->Values[j] = LoadFloat(Entry + TRANSFORM_HEADER_SIZE + 4 * j);
        Position += Stride;
    }
    if (Position != Record->Length)
        return "storyboard has data after its transforms";
    return NULL;
}

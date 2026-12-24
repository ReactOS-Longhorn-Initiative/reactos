/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     DUIXML parser built on XmlLite
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 *              Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "DUser.h"
#include <uxtheme.h>
#include <wincodec.h>
#include <shlwapi.h>
#include <new>
#include <vector>
#include <string>
#include "DUIParseRecorder.h"
#include "StyleSheetImpl.h"

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

typedef HRESULT (WINAPI* CreateXmlReaderProc)(
    _In_ REFIID Riid,
    _Outptr_ void** Result,
    _In_opt_ IMalloc* Malloc);

typedef HRESULT (WINAPI* CreateXmlReaderInputWithEncodingNameProc)(
    _In_ IUnknown* InputStream,
    _In_opt_ IMalloc* Malloc,
    _In_z_ const WCHAR* EncodingName,
    _In_ BOOL EncodingHint,
    _In_opt_z_ const WCHAR* BaseUri,
    _Outptr_ IXmlReaderInput** Result);

/* "rp" values are relative pixels at this DPI */
static const int s_ReferenceDpi = 96;

/* sgraphic() resources come in one variant per 25% scale step */
static const int s_DpiPerScaleStep = 24;

static const WORD s_BitmapBitsPerPixel = 32;
static const UINT s_BitmapBytesPerPixel = 4;
static const UINT s_NoTransparentColor = 0xFFFFFFFF;

static const BYTE s_Utf16LeBom[] = { 0xFF, 0xFE };
static const BYTE s_Utf8Bom[] = { 0xEF, 0xBB, 0xBF };

/* Bits of the active="..." input activation mask */
enum RosuiActiveFlags
{
    RosuiActive_Mouse = 1,
    RosuiActive_Keyboard = 2,
    RosuiActive_NoSyncFocus = 4,
};

struct RosuiConditionName
{
    const wchar_t* Name;
    ConditionType Type;
};

static const RosuiConditionName s_ConditionNames[] =
{
    { L"if", If },
    { L"unless", Unless },
    { L"ifgreater", IfGreater },
    { L"ifgreaterequal", IfGreaterOrEqual },
    { L"ifless", IfLess },
    { L"iflesserequal", IfLessOrEqual },
};

/* Value conversion helpers **************************************************/

static
bool
RosuiEquals(
    _In_opt_z_ const wchar_t* Text,
    _In_z_ const wchar_t* Expected)
{
    return Text && !_wcsicmp(Text, Expected);
}

static
bool
RosuiHasPrefix(
    _In_opt_z_ const wchar_t* Text,
    _In_z_ const wchar_t* Prefix)
{
    return Text && !_wcsnicmp(Text, Prefix, wcslen(Prefix));
}

/* Returns the first case insensitive match of Needle in Haystack, or NULL */
static
const wchar_t*
RosuiFindNoCase(
    _In_z_ const wchar_t* Haystack,
    _In_z_ const wchar_t* Needle)
{
    size_t NeedleLength = wcslen(Needle);

    for (const wchar_t* Cursor = Haystack; *Cursor; Cursor++)
    {
        if (!_wcsnicmp(Cursor, Needle, NeedleLength))
            return Cursor;
    }

    return NULL;
}

static
bool
RosuiContains(
    _In_z_ const wchar_t* Haystack,
    _In_z_ const wchar_t* Needle)
{
    return RosuiFindNoCase(Haystack, Needle) != NULL;
}

static
bool
RosuiIsSeparator(
    _In_ wchar_t Char)
{
    return Char == L' ' || Char == L'\t' || Char == L',' || Char == L'(' || Char == L')' ||
           Char == L'|';
}

static
bool
RosuiIsDigit(
    _In_ wchar_t Char)
{
    return Char >= L'0' && Char <= L'9';
}

static
bool
RosuiIsHexDigit(
    _In_ wchar_t Char)
{
    return RosuiIsDigit(Char) || (Char >= L'a' && Char <= L'f') || (Char >= L'A' && Char <= L'F');
}

static
bool
RosuiIsLetter(
    _In_ wchar_t Char)
{
    return (Char >= L'a' && Char <= L'z') || (Char >= L'A' && Char <= L'Z');
}

/*
 * Reads the next integer after any separators. Accepts decimal or 0x hex with an optional
 * unit suffix; "rp" scales by the system DPI and every other suffix is ignored.
 */
static
bool
RosuiParseIntToken(
    _Inout_ const wchar_t** Cursor,
    _Out_ int* Result)
{
    const wchar_t* Text = *Cursor;
    while (RosuiIsSeparator(*Text))
        Text++;

    const wchar_t* Start = Text;
    bool IsNegative = false;
    if (*Text == L'-')
    {
        IsNegative = true;
        Text++;
    }

    if (!RosuiIsDigit(*Text))
    {
        *Cursor = Start;
        return false;
    }

    long Number = 0;
    if (Text[0] == L'0' && (Text[1] == L'x' || Text[1] == L'X'))
    {
        for (Text += 2; RosuiIsHexDigit(*Text); Text++)
        {
            int Digit = RosuiIsDigit(*Text) ? (*Text - L'0') : ((*Text | 0x20) - L'a' + 10);
            Number = Number * 16 + Digit;
        }
    }
    else
    {
        for (; RosuiIsDigit(*Text); Text++)
            Number = Number * 10 + (*Text - L'0');
    }

    /* "pt" stays in points; font creation converts those by DPI */
    const wchar_t* Suffix = Text;
    while (RosuiIsLetter(*Text))
        Text++;

    if (Text - Suffix == 2 && (Suffix[0] | 0x20) == L'r' && (Suffix[1] | 0x20) == L'p')
        Number = MulDiv(static_cast<int>(Number), RosuiGetSystemDPI(), s_ReferenceDpi);

    *Cursor = Text;
    *Result = IsNegative ? -static_cast<int>(Number) : static_cast<int>(Number);
    return true;
}

static
int
RosuiParseContentAlign(
    _In_z_ const wchar_t* Text)
{
    int Flags = 0;
    bool IsWrapped = RosuiContains(Text, L"wrap");

    if (RosuiContains(Text, L"center"))
        Flags |= DT_CENTER;
    else if (RosuiContains(Text, L"right"))
        Flags |= DT_RIGHT;
    else
        Flags |= DT_LEFT;

    if (RosuiContains(Text, L"middle"))
        Flags |= DT_VCENTER | DT_SINGLELINE;
    else if (RosuiContains(Text, L"bottom"))
        Flags |= DT_BOTTOM | DT_SINGLELINE;
    else
        Flags |= DT_TOP;

    if (IsWrapped)
        Flags = (Flags & ~DT_SINGLELINE) | DT_WORDBREAK;
    else if (RosuiContains(Text, L"pathellipsis"))
        Flags |= DT_PATH_ELLIPSIS;
    else if (RosuiContains(Text, L"endellipsis"))
        Flags |= DT_END_ELLIPSIS;

    return Flags;
}

/* System colors by markup name, stored as ROSUI_SYSCOLOR_BASE plus the COLOR_* index */
static const struct
{
    const wchar_t* Name;
    int Index;
} s_SysColorNames[] =
{
    { L"scrollbar", COLOR_SCROLLBAR },
    { L"background", COLOR_BACKGROUND },
    { L"activecaption", COLOR_ACTIVECAPTION },
    { L"inactivecaption", COLOR_INACTIVECAPTION },
    { L"menu", COLOR_MENU },
    { L"window", COLOR_WINDOW },
    { L"windowframe", COLOR_WINDOWFRAME },
    { L"menutext", COLOR_MENUTEXT },
    { L"windowtext", COLOR_WINDOWTEXT },
    { L"captiontext", COLOR_CAPTIONTEXT },
    { L"activeborder", COLOR_ACTIVEBORDER },
    { L"inactiveborder", COLOR_INACTIVEBORDER },
    { L"appworkspace", COLOR_APPWORKSPACE },
    { L"highlight", COLOR_HIGHLIGHT },
    { L"highlighttext", COLOR_HIGHLIGHTTEXT },
    { L"buttonface", COLOR_BTNFACE },
    { L"buttonshadow", COLOR_BTNSHADOW },
    { L"graytext", COLOR_GRAYTEXT },
    { L"buttontext", COLOR_BTNTEXT },
    { L"inactivecaptiontext", COLOR_INACTIVECAPTIONTEXT },
    { L"buttonhighlight", COLOR_BTNHIGHLIGHT },
    { L"threedarkshadow", COLOR_3DDKSHADOW },
    { L"threedlight", COLOR_3DLIGHT },
    { L"infotext", COLOR_INFOTEXT },
    { L"infobackground", COLOR_INFOBK },
    { L"hotlight", COLOR_HOTLIGHT },
    { L"gradientactivecaption", COLOR_GRADIENTACTIVECAPTION },
    { L"gradientinactivecaption", COLOR_GRADIENTINACTIVECAPTION },
    { L"menuhilight", COLOR_MENUHILIGHT },
    { L"menubar", COLOR_MENUBAR },
};

static
void
RosuiSkipBlanks(
    _Inout_ const wchar_t** Cursor)
{
    while (**Cursor == L' ' || **Cursor == L'\t' || **Cursor == L'\r' || **Cursor == L'\n')
        (*Cursor)++;
}

/* Reads a name such as "buttonface" or "CPLCommandModule::CommandModule" */
static
bool
RosuiReadName(
    _Inout_ const wchar_t** Cursor,
    _Out_writes_z_(Size) wchar_t* Name,
    _In_ size_t Size)
{
    size_t Length = 0;

    RosuiSkipBlanks(Cursor);
    while ((RosuiIsLetter(**Cursor) || RosuiIsDigit(**Cursor) || **Cursor == L'_' ||
            **Cursor == L':' || **Cursor == L'.') && Length + 1 < Size)
    {
        Name[Length++] = *(*Cursor)++;
    }

    Name[Length] = L'\0';
    return Length != 0;
}

/* Steps over the expected separator or closing parenthesis */
static
bool
RosuiExpect(
    _Inout_ const wchar_t** Cursor,
    _In_ wchar_t Char)
{
    RosuiSkipBlanks(Cursor);
    if (**Cursor != Char)
        return false;

    (*Cursor)++;
    return true;
}

static
bool
RosuiReadIntArg(
    _Inout_ const wchar_t** Cursor,
    _Out_ int* Result)
{
    RosuiSkipBlanks(Cursor);
    return RosuiParseIntToken(Cursor, Result);
}

static
Value*
RosuiParseColorExpr(
    _Inout_ const wchar_t** Cursor,
    _In_opt_ HWND ThemeWindow);

/* The ARGB color of a color expression; system and standard colors are opaque */
static
bool
RosuiColorOfValue(
    _In_opt_ Value* ColorValue,
    _Out_ COLORREF* Color)
{
    if (!ColorValue)
        return false;

    if (ColorValue->GetType() == (int)ValueType::Int)
    {
        *Color = ColorFromEnumI(ColorValue->GetInt()) | 0xFF000000;
        return true;
    }

    const Fill* ColorFill = ColorValue->GetFill();
    if (!ColorFill || ColorFill->dType != ROSUI_FILL_SOLID)
        return false;

    *Color = ColorFill->ref.cr;
    return true;
}

/* gtc(<theme class>, <part>, <state>, <property>) resolved through GetThemeColor */
static
Value*
RosuiParseThemeColor(
    _Inout_ const wchar_t** Cursor,
    _In_opt_ HWND ThemeWindow)
{
    wchar_t ThemeClass[64];
    int Part;
    int State;
    int PropertyId;

    if (!RosuiReadName(Cursor, ThemeClass, _countof(ThemeClass)) || !RosuiExpect(Cursor, L',') ||
        !RosuiReadIntArg(Cursor, &Part) || !RosuiExpect(Cursor, L',') ||
        !RosuiReadIntArg(Cursor, &State) || !RosuiExpect(Cursor, L',') ||
        !RosuiReadIntArg(Cursor, &PropertyId) || !RosuiExpect(Cursor, L')'))
    {
        return NULL;
    }

    /* The handle belongs to the cache, which a theme change flushes */
    HTHEME Theme;
    if (FAILED(RosuiGetThemeHandle(ThemeWindow, ThemeClass, &Theme)))
        return NULL;

    COLORREF Color = 0;
    HRESULT hr = GetThemeColor(Theme, Part, State, PropertyId, &Color);
    if (FAILED(hr))
        return NULL;

    return Value::CreateColor(Color | 0xFF000000);
}

/* gradient(<color>, <color>, [<color>,] <type>) */
static
Value*
RosuiParseGradient(
    _Inout_ const wchar_t** Cursor,
    _In_opt_ HWND ThemeWindow)
{
    COLORREF Colors[3];
    int ColorCount = 0;
    int Type = 0;

    for (;;)
    {
        RosuiSkipBlanks(Cursor);
        if (RosuiIsDigit(**Cursor))
        {
            if (!RosuiReadIntArg(Cursor, &Type) || !RosuiExpect(Cursor, L')'))
                return NULL;
            break;
        }

        if (ColorCount == _countof(Colors))
            return NULL;

        Value* ColorValue = RosuiParseColorExpr(Cursor, ThemeWindow);
        bool IsColor = RosuiColorOfValue(ColorValue, &Colors[ColorCount]);
        if (ColorValue)
            ColorValue->Release();

        if (!IsColor || !RosuiExpect(Cursor, L','))
            return NULL;

        ColorCount++;
    }

    if (ColorCount == 2)
        return Value::CreateColor(Colors[0], Colors[1], (unsigned char)Type);

    if (ColorCount == 3)
        return Value::CreateColor(Colors[0], Colors[1], Colors[2], (unsigned char)Type);

    return NULL;
}

/*
 * One color expression: themeable(a, b), argb(), rgb(), gradient(), dtb(), dfc(), gtc(),
 * a system color name or a standard color name.
 */
static
Value*
RosuiParseColorExpr(
    _Inout_ const wchar_t** Cursor,
    _In_opt_ HWND ThemeWindow)
{
    wchar_t Name[64];
    if (!RosuiReadName(Cursor, Name, _countof(Name)))
        return NULL;

    RosuiSkipBlanks(Cursor);
    if (**Cursor != L'(')
    {
        for (size_t i = 0; i < _countof(s_SysColorNames); i++)
        {
            if (!_wcsicmp(Name, s_SysColorNames[i].Name))
                return Value::CreateInt(ROSUI_SYSCOLOR_BASE + s_SysColorNames[i].Index);
        }

        UINT StdColor = FindStdColor(Name);
        if (StdColor != (UINT)-1)
            return Value::CreateInt((int)StdColor);

        return NULL;
    }

    (*Cursor)++;

    if (!_wcsicmp(Name, L"themeable"))
    {
        Value* Themed = RosuiParseColorExpr(Cursor, ThemeWindow);
        Value* Unthemed = NULL;
        if (RosuiExpect(Cursor, L','))
            Unthemed = RosuiParseColorExpr(Cursor, ThemeWindow);

        bool IsComplete = RosuiExpect(Cursor, L')');
        Value* Chosen = (IsAppThemed() && IsThemeActive()) ? Themed : Unthemed;
        Value* Dropped = (Chosen == Themed) ? Unthemed : Themed;
        if (Dropped)
            Dropped->Release();

        if (!IsComplete && Chosen)
        {
            Chosen->Release();
            Chosen = NULL;
        }

        return Chosen;
    }

    if (!_wcsicmp(Name, L"argb") || !_wcsicmp(Name, L"rgb"))
    {
        bool HasAlpha = (Name[0] | 0x20) == L'a';
        int Alpha = 255;
        int Red;
        int Green;
        int Blue;

        if ((HasAlpha && (!RosuiReadIntArg(Cursor, &Alpha) || !RosuiExpect(Cursor, L','))) ||
            !RosuiReadIntArg(Cursor, &Red) || !RosuiExpect(Cursor, L',') ||
            !RosuiReadIntArg(Cursor, &Green) || !RosuiExpect(Cursor, L',') ||
            !RosuiReadIntArg(Cursor, &Blue) || !RosuiExpect(Cursor, L')'))
        {
            return NULL;
        }

        return Value::CreateColor(((DWORD)(BYTE)Alpha << 24) | RGB(Red, Green, Blue));
    }

    if (!_wcsicmp(Name, L"gradient"))
        return RosuiParseGradient(Cursor, ThemeWindow);

    if (!_wcsicmp(Name, L"gtc"))
        return RosuiParseThemeColor(Cursor, ThemeWindow);

    if (!_wcsicmp(Name, L"dtb"))
    {
        wchar_t ThemeClass[64];
        int Part;
        int State;

        if (!RosuiReadName(Cursor, ThemeClass, _countof(ThemeClass)) || !RosuiExpect(Cursor, L',') ||
            !RosuiReadIntArg(Cursor, &Part) || !RosuiExpect(Cursor, L',') ||
            !RosuiReadIntArg(Cursor, &State) || !RosuiExpect(Cursor, L')'))
        {
            return NULL;
        }

        return Value::CreateDTBFill(ThemeClass, Part, State);
    }

    if (!_wcsicmp(Name, L"dfc"))
    {
        int Type;
        int State;

        if (!RosuiReadIntArg(Cursor, &Type) || !RosuiExpect(Cursor, L',') ||
            !RosuiReadIntArg(Cursor, &State) || !RosuiExpect(Cursor, L')'))
        {
            return NULL;
        }

        return Value::CreateDFCFill((UINT)Type, (UINT)State);
    }

    return NULL;
}

/* A whole attribute holding one color expression */
static
Value*
RosuiParseColorAttribute(
    _In_z_ const wchar_t* Text,
    _In_opt_ HWND ThemeWindow)
{
    const wchar_t* Cursor = Text;
    Value* Result = RosuiParseColorExpr(&Cursor, ThemeWindow);

    RosuiSkipBlanks(&Cursor);
    if (Result && *Cursor)
    {
        Result->Release();
        Result = NULL;
    }

    return Result;
}

/* An enum name from the property's map, or "a|b" combinations of them */
static
bool
RosuiParseEnumValue(
    _In_ const PropertyInfo* Property,
    _In_z_ const wchar_t* Text,
    _Out_ int* Result)
{
    if (!Property->EnumValueMap)
        return false;

    int Value = 0;
    const wchar_t* Cursor = Text;
    while (*Cursor)
    {
        wchar_t Name[64];
        if (!RosuiReadName(&Cursor, Name, _countof(Name)))
            return false;

        bool IsFound = false;
        for (auto* Entry = Property->EnumValueMap; Entry->Name; Entry++)
        {
            if (!_wcsicmp(Entry->Name, Name))
            {
                Value |= Entry->Value;
                IsFound = true;
                break;
            }
        }

        if (!IsFound)
            return false;

        RosuiSkipBlanks(&Cursor);
        if (*Cursor == L'|')
            Cursor++;
        else if (*Cursor)
            return false;
    }

    *Result = Value;
    return true;
}

/* Fallback for properties the name based conversion does not know, driven by the declared type */
static
Value*
RosuiConvertByPropertyType(
    _In_ const PropertyInfo* Property,
    _In_z_ const wchar_t* Text,
    _In_opt_ HWND ThemeWindow)
{
    if (!Property->Capability)
        return NULL;

    int Number;
    const wchar_t* Cursor = Text;

    switch (Property->Capability->Type)
    {
        case ValueType::String:
            return Value::CreateString(Text, NULL);

        case ValueType::Bool:
            return Value::CreateBool(!_wcsicmp(Text, L"true"));

        case ValueType::Atom:
        {
            /* Markup writes atoms as atom(<name>) */
            wchar_t Name[128];
            if (!_wcsnicmp(Text, L"atom(", 5))
            {
                Cursor = Text + 5;
                if (!RosuiReadName(&Cursor, Name, _countof(Name)) || !RosuiExpect(&Cursor, L')'))
                    return NULL;
                return Value::CreateAtom(Name);
            }
            return Value::CreateAtom(Text);
        }

        case ValueType::Int:
            if (RosuiParseEnumValue(Property, Text, &Number) || RosuiParseIntToken(&Cursor, &Number))
                return Value::CreateInt(Number);
            return NULL;

        case ValueType::Color:
            return RosuiParseColorAttribute(Text, ThemeWindow);

        default:
            return NULL;
    }
}

/* Skips the "name(" of a function style value, or returns the value as is */
static
const wchar_t*
RosuiSkipFunctionName(
    _In_z_ const wchar_t* Text)
{
    const wchar_t* Open = wcschr(Text, L'(');
    return Open ? Open + 1 : Text;
}

/*
 * Converts a raw attribute string such as "rect(24rp,0rp,24rp,20rp)" or "top" into a
 * Value. Unsupported forms return NULL and the attribute is not applied.
 */
static
Value*
RosuiConvertAttribute(
    _In_opt_z_ const wchar_t* Name,
    _In_opt_z_ const wchar_t* Text,
    _In_opt_ HWND ThemeWindow)
{
    if (!Name || !Text)
        return NULL;

    if (RosuiEquals(Name, L"layoutpos"))
    {
        int Position = ROSUI_LP_AUTO;

        if (RosuiContains(Text, L"absolute"))
            Position = ROSUI_LP_ABSOLUTE;
        else if (RosuiContains(Text, L"none"))
            Position = ROSUI_LP_NONE;
        else if (RosuiContains(Text, L"client"))
            Position = ROSUI_LP_CLIENT;
        else if (RosuiContains(Text, L"top"))
            Position = ROSUI_LP_TOP;
        else if (RosuiContains(Text, L"bottom"))
            Position = ROSUI_LP_BOTTOM;
        else if (RosuiContains(Text, L"left"))
            Position = ROSUI_LP_LEFT;
        else if (RosuiContains(Text, L"right"))
            Position = ROSUI_LP_RIGHT;

        return Value::CreateInt(Position);
    }

    /* Each element needs a layout object of its own, which _RecordElementLayout arranges */
    if (RosuiEquals(Name, L"layout"))
        return NULL;

    if (RosuiEquals(Name, L"contentalign"))
        return Value::CreateInt(RosuiParseContentAlign(Text));

    if (RosuiEquals(Name, L"width") || RosuiEquals(Name, L"height") ||
        RosuiEquals(Name, L"fontsize"))
    {
        const wchar_t* Cursor = Text;
        int Number = 0;

        if (RosuiParseIntToken(&Cursor, &Number))
            return Value::CreateInt(Number);

        return NULL;
    }

    if (RosuiEquals(Name, L"padding") || RosuiEquals(Name, L"margin") ||
        RosuiEquals(Name, L"borderthickness"))
    {
        const wchar_t* Cursor = RosuiSkipFunctionName(Text);
        int Left = 0;
        int Top = 0;
        int Right = 0;
        int Bottom = 0;

        if (RosuiParseIntToken(&Cursor, &Left) &&
            RosuiParseIntToken(&Cursor, &Top) &&
            RosuiParseIntToken(&Cursor, &Right) &&
            RosuiParseIntToken(&Cursor, &Bottom))
        {
            return Value::CreateRect(Left, Top, Right, Bottom);
        }

        return NULL;
    }

    if (RosuiEquals(Name, L"minsize") || RosuiEquals(Name, L"extent"))
    {
        const wchar_t* Cursor = RosuiSkipFunctionName(Text);
        int Width = 0;
        int Height = 0;

        if (RosuiParseIntToken(&Cursor, &Width) && RosuiParseIntToken(&Cursor, &Height))
            return Value::CreateSize(Width, Height);

        return NULL;
    }

    if (RosuiEquals(Name, L"foreground") || RosuiEquals(Name, L"background") ||
        RosuiEquals(Name, L"bordercolor"))
    {
        return RosuiParseColorAttribute(Text, ThemeWindow);
    }

    if (RosuiEquals(Name, L"accessible") || RosuiEquals(Name, L"enabled") ||
        RosuiEquals(Name, L"selected") || RosuiEquals(Name, L"visible") ||
        RosuiEquals(Name, L"keyfocused") || RosuiEquals(Name, L"mousefocused"))
    {
        return Value::CreateBool(RosuiEquals(Text, L"true"));
    }

    /* class drives stylesheet matching, so it stays a string */
    if (RosuiEquals(Name, L"class"))
        return Value::CreateString(Text, NULL);

    /* id="Atom(<name>)" or a bare name becomes an atom for FindDescendent and StrToID */
    if (RosuiEquals(Name, L"id"))
    {
        const wchar_t* AtomName = Text;
        wchar_t Buffer[128] = { 0 };
        const int MaxLength = static_cast<int>(_countof(Buffer)) - 1;

        if (RosuiHasPrefix(AtomName, L"atom("))
            AtomName += wcslen(L"atom(");

        for (int i = 0; AtomName[i] && AtomName[i] != L')' && i < MaxLength; i++)
            Buffer[i] = AtomName[i];

        return Value::CreateAtom(Buffer);
    }

    if (RosuiEquals(Name, L"active"))
    {
        int Active = 0;

        if (RosuiContains(Text, L"mouse"))
            Active |= RosuiActive_Mouse;
        if (RosuiContains(Text, L"keyboard"))
            Active |= RosuiActive_Keyboard;
        if (RosuiContains(Text, L"nosyncfocus"))
            Active |= RosuiActive_NoSyncFocus;
        if (RosuiContains(Text, L"inactive"))
            Active = 0;

        return Value::CreateInt(Active);
    }

    /* TODO: font, cursor and accrole */
    if (RosuiEquals(Name, L"font") || RosuiEquals(Name, L"cursor") ||
        RosuiEquals(Name, L"accrole"))
    {
        return NULL;
    }

    if (RosuiHasPrefix(Text, L"resstr(") || RosuiHasPrefix(Text, L"icon(") ||
        RosuiHasPrefix(Text, L"themeable(") || RosuiHasPrefix(Text, L"argb("))
    {
        return NULL;
    }

    /* A theme part drawn as the content */
    if (RosuiEquals(Name, L"content") && RosuiHasPrefix(Text, L"dtb("))
        return RosuiParseColorAttribute(Text, ThemeWindow);

    if (RosuiEquals(Name, L"content"))
        return Value::CreateString(Text, NULL);

    return NULL;
}

/* Layout classes markup can name in layout="name(params)" */
struct RosuiLayoutName
{
    const wchar_t* Name;
    RosuiLayoutCreator Creator;
};

static const RosuiLayoutName s_LayoutNames[] =
{
    { L"borderlayout", BorderLayout::Create },
    { L"filllayout", FillLayout::Create },
    { L"flowlayout", FlowLayout::Create },
    { L"gridlayout", GridLayout::Create },
    { L"ninegridlayout", NineGridLayout::Create },
    { L"rowlayout", RowLayout::Create },
    { L"shellborderlayout", ShellBorderLayout::Create },
    { L"tablelayout", TableLayout::Create },
    { L"verticalflowlayout", VerticalFlowLayout::Create },
};

/* Splits "flowlayout(1, 3, 2, 3)" into the layout's factory and its integer parameters */
static
bool
RosuiParseLayoutText(
    _In_z_ const wchar_t* Text,
    _Out_ RosuiLayoutCreator* Creator,
    _Out_ std::vector<int>* Params)
{
    const wchar_t* Cursor = Text;
    wchar_t Name[64];
    size_t i;

    *Creator = NULL;
    Params->clear();

    if (!RosuiReadName(&Cursor, Name, _countof(Name)))
        return false;

    for (i = 0; i < _countof(s_LayoutNames); i++)
    {
        if (!_wcsicmp(Name, s_LayoutNames[i].Name))
        {
            *Creator = s_LayoutNames[i].Creator;
            break;
        }
    }

    if (!*Creator)
        return false;

    /* The parameter list is optional */
    RosuiSkipBlanks(&Cursor);
    if (!*Cursor)
        return true;

    if (!RosuiExpect(&Cursor, L'('))
        return false;

    for (;;)
    {
        int Number;

        if (RosuiExpect(&Cursor, L')'))
            break;

        if (!RosuiParseIntToken(&Cursor, &Number))
            return false;

        Params->push_back(Number);
    }

    RosuiSkipBlanks(&Cursor);
    return *Cursor == L'\0';
}

/* Decodes a "PNG" resource into a 32bpp premultiplied alpha DIB section */
static
HBITMAP
RosuiLoadPngResource(
    _In_opt_ HINSTANCE Module,
    _In_ int ResourceId)
{
    HRSRC Resource = FindResourceW(Module, MAKEINTRESOURCEW(ResourceId), L"PNG");
    if (!Resource)
        return NULL;

    HGLOBAL ResourceData = LoadResource(Module, Resource);
    DWORD ResourceSize = SizeofResource(Module, Resource);
    const BYTE* ResourceBytes = static_cast<const BYTE*>(LockResource(ResourceData));
    if (!ResourceBytes || !ResourceSize)
        return NULL;

    IStream* Stream = SHCreateMemStream(ResourceBytes, ResourceSize);
    if (!Stream)
        return NULL;

    HBITMAP Bitmap = NULL;
    IWICImagingFactory* Factory = NULL;
    IWICBitmapDecoder* Decoder = NULL;
    IWICBitmapFrameDecode* Frame = NULL;
    IWICFormatConverter* Converter = NULL;
    UINT Width = 0;
    UINT Height = 0;
    BITMAPINFO DibInfo = {};
    void* DibBits = NULL;

    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                IID_IWICImagingFactory, reinterpret_cast<void**>(&Factory))))
    {
        goto Cleanup;
    }

    if (FAILED(Factory->CreateDecoderFromStream(Stream, NULL, WICDecodeMetadataCacheOnDemand,
                                                &Decoder)))
    {
        goto Cleanup;
    }

    if (FAILED(Decoder->GetFrame(0, &Frame)))
        goto Cleanup;

    if (FAILED(Factory->CreateFormatConverter(&Converter)))
        goto Cleanup;

    if (FAILED(Converter->Initialize(Frame, GUID_WICPixelFormat32bppPBGRA,
                                     WICBitmapDitherTypeNone, NULL, 0.0,
                                     WICBitmapPaletteTypeCustom)))
    {
        goto Cleanup;
    }

    Converter->GetSize(&Width, &Height);
    if (!Width || !Height)
        goto Cleanup;

    DibInfo.bmiHeader.biSize = sizeof(DibInfo.bmiHeader);
    DibInfo.bmiHeader.biWidth = static_cast<LONG>(Width);
    DibInfo.bmiHeader.biHeight = -static_cast<LONG>(Height);
    DibInfo.bmiHeader.biPlanes = 1;
    DibInfo.bmiHeader.biBitCount = s_BitmapBitsPerPixel;
    DibInfo.bmiHeader.biCompression = BI_RGB;

    /* Negative height makes the DIB top-down like the WIC pixels */
    Bitmap = CreateDIBSection(NULL, &DibInfo, DIB_RGB_COLORS, &DibBits, NULL, 0);
    if (Bitmap && FAILED(Converter->CopyPixels(NULL, Width * s_BitmapBytesPerPixel,
                                               Width * Height * s_BitmapBytesPerPixel,
                                               static_cast<BYTE*>(DibBits))))
    {
        DeleteObject(Bitmap);
        Bitmap = NULL;
    }

Cleanup:
    if (Converter)
        Converter->Release();
    if (Frame)
        Frame->Release();
    if (Decoder)
        Decoder->Release();
    if (Factory)
        Factory->Release();

    Stream->Release();
    return Bitmap;
}

/*
 * graphic(<resid>, ...) or sgraphic(<resid>, <scale steps>, ...). sgraphic picks the
 * variant for the current DPI from consecutive resource ids, one per scale step.
 */
static
Value*
RosuiLoadGraphic(
    _In_z_ const wchar_t* Text,
    _In_opt_ HINSTANCE Module)
{
    const wchar_t* Cursor = wcschr(Text, L'(');
    if (!Cursor)
        return NULL;

    Cursor++;

    int ResourceId = 0;
    if (!RosuiParseIntToken(&Cursor, &ResourceId))
        return NULL;

    if (RosuiHasPrefix(Text, L"sgraphic("))
    {
        int ScaleSteps = 0;

        if (RosuiParseIntToken(&Cursor, &ScaleSteps) && ScaleSteps > 0)
        {
            int ScaleStep = (RosuiGetSystemDPI() - s_ReferenceDpi) / s_DpiPerScaleStep;
            if (ScaleStep < 0)
                ScaleStep = 0;
            if (ScaleStep > ScaleSteps - 1)
                ScaleStep = ScaleSteps - 1;

            ResourceId += ScaleStep;
        }
    }

    /* library(<dll>) names the module holding the resource */
    const wchar_t* Library = RosuiFindNoCase(Text, L"library(");
    if (Library)
    {
        wchar_t ModuleName[MAX_PATH];
        size_t Length = 0;

        Library += wcslen(L"library(");
        while (*Library == L' ')
            Library++;
        while (Library[Length] && Library[Length] != L')' && Length + 1 < _countof(ModuleName))
        {
            ModuleName[Length] = Library[Length];
            Length++;
        }
        ModuleName[Length] = L'\0';

        HMODULE Named = GetModuleHandleW(ModuleName);
        if (!Named)
            Named = LoadLibraryExW(ModuleName, NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        if (Named)
            Module = Named;
    }

    /* Classic bitmap resources first, then "PNG" resources */
    HBITMAP Bitmap = static_cast<HBITMAP>(LoadImageW(Module, MAKEINTRESOURCEW(ResourceId),
                                                     IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    if (!Bitmap)
        Bitmap = RosuiLoadPngResource(Module, ResourceId);

    if (!Bitmap)
        return NULL;

    /* CreateGraphic keeps its own copy of the bitmap */
    Value* Graphic = Value::CreateGraphic(Bitmap, ROSUI_GRAPHIC_MODE_PER_PIXEL_ALPHA,
                                          s_NoTransparentColor, false, false, false);
    DeleteObject(Bitmap);
    return Graphic;
}

/* content="icon(<id>, sysmetric(<cx>), sysmetric(<cy>), library(<dll>))" */
static
Value*
RosuiLoadIconContent(
    _In_z_ const wchar_t* Text)
{
    const wchar_t* Cursor = wcschr(Text, L'(');
    if (!Cursor)
        return NULL;

    Cursor++;

    int IconId = 0;
    if (!RosuiParseIntToken(&Cursor, &IconId))
        return NULL;

    int Width = GetSystemMetrics(SM_CXSMICON);
    int Height = GetSystemMetrics(SM_CYSMICON);

    const wchar_t* WidthMetric = wcsstr(Text, L"sysmetric(");
    if (WidthMetric)
    {
        const wchar_t* MetricCursor = WidthMetric + wcslen(L"sysmetric(");
        int Metric = 0;

        if (RosuiParseIntToken(&MetricCursor, &Metric))
            Width = GetSystemMetrics(Metric);

        const wchar_t* HeightMetric = wcsstr(MetricCursor, L"sysmetric(");
        if (HeightMetric)
        {
            MetricCursor = HeightMetric + wcslen(L"sysmetric(");
            Metric = 0;

            if (RosuiParseIntToken(&MetricCursor, &Metric))
                Height = GetSystemMetrics(Metric);
        }
    }

    wchar_t LibraryName[128] = { 0 };
    const int MaxLength = static_cast<int>(_countof(LibraryName)) - 1;
    const wchar_t* Library = wcsstr(Text, L"library(");
    if (Library)
    {
        Library += wcslen(L"library(");

        int i = 0;
        for (; Library[i] && Library[i] != L')' && i < MaxLength; i++)
            LibraryName[i] = Library[i];

        LibraryName[i] = L'\0';
    }

    HINSTANCE Module = LibraryName[0] ? LoadLibraryW(LibraryName) : GetModuleHandleW(NULL);
    HICON Icon = static_cast<HICON>(LoadImageW(Module, MAKEINTRESOURCEW(IconId), IMAGE_ICON,
                                               Width, Height, LR_DEFAULTCOLOR | LR_SHARED));
    if (!Icon)
        return NULL;

    return Value::CreateGraphic(Icon, false, false, false);
}

/*
 * UIFILE resources are UTF-16LE with a BOM or, like ExplorerFrame's, UTF-8 with or
 * without one. Returns a NUL terminated wide copy the caller deletes, or NULL.
 */
static
wchar_t*
RosuiResourceToWide(
    _In_reads_bytes_opt_(ByteSize) const void* Data,
    _In_ DWORD ByteSize)
{
    const BYTE* Bytes = static_cast<const BYTE*>(Data);
    if (!Bytes)
        return NULL;

    if (ByteSize >= sizeof(s_Utf16LeBom) && !memcmp(Bytes, s_Utf16LeBom, sizeof(s_Utf16LeBom)))
    {
        DWORD CharCount = (ByteSize - sizeof(s_Utf16LeBom)) / sizeof(wchar_t);
        wchar_t* Wide = new (std::nothrow) wchar_t[CharCount + 1];
        if (!Wide)
            return NULL;

        memcpy(Wide, Bytes + sizeof(s_Utf16LeBom), CharCount * sizeof(wchar_t));
        Wide[CharCount] = L'\0';
        return Wide;
    }

    /* Without a UTF-16 BOM the bytes are UTF-8; stray U+FEFF must not reach the markup */
    DWORD Offset = 0;
    while (ByteSize - Offset >= sizeof(s_Utf8Bom) &&
           !memcmp(Bytes + Offset, s_Utf8Bom, sizeof(s_Utf8Bom)))
    {
        Offset += sizeof(s_Utf8Bom);
    }

    LPCCH Utf8 = reinterpret_cast<LPCCH>(Bytes + Offset);
    int Utf8Length = static_cast<int>(ByteSize - Offset);
    int WideLength = MultiByteToWideChar(CP_UTF8, 0, Utf8, Utf8Length, NULL, 0);
    if (WideLength <= 0)
        return NULL;

    wchar_t* Wide = new (std::nothrow) wchar_t[WideLength + 1];
    if (!Wide)
        return NULL;

    MultiByteToWideChar(CP_UTF8, 0, Utf8, Utf8Length, Wide, WideLength);
    Wide[WideLength] = L'\0';
    return Wide;
}

static
ConditionType
RosuiConditionFromName(
    _In_z_ const wchar_t* Name)
{
    for (const RosuiConditionName& Entry : s_ConditionNames)
    {
        if (!_wcsicmp(Name, Entry.Name))
            return Entry.Type;
    }

    return None;
}

/* DUIXmlParser **************************************************************/

DUIXmlParser::DUIXmlParser(
    _In_ const DUIXmlParser& Other)
{
}

DUIXmlParser::DUIXmlParser() :
    m_XmlLiteModule(NULL),
    m_HInstance(NULL),
    m_ResourceHInstance(NULL),
    m_XmlReader(NULL),
    m_ValueParser(NULL),
    m_UnknownAttrCallback(NULL),
    m_UnknownAttrContext(NULL),
    m_Recorder(NULL),
    m_OwnerThreadId(0),
    m_EnterCount(0),
    m_ThemeRootWindow(NULL)
{
}

DUIXmlParser::~DUIXmlParser()
{
    _DestroyTables();
    for (DUIParsePlayer* Player : m_ParsePlayers)
        delete Player;
    for (ParsedSheet& Entry : m_StyleSheets)
        delete[] Entry.ResId;
    delete m_ValueParser;
    delete m_Recorder;
    if (m_XmlLiteModule)
        FreeLibrary(m_XmlLiteModule);
}

DUIXmlParser&
DUIXmlParser::operator=(
    _In_ const DUIXmlParser& Other)
{
    return *this;
}

HRESULT
WINAPI
DUIXmlParser::Create(
    _Outptr_ DUIXmlParser** Result,
    _In_opt_ GetSheetCallback SheetCallback,
    _In_opt_ void* SheetContext,
    _In_opt_ ParseErrorCallback ErrorCallback,
    _In_opt_ void* ErrorContext)
{
    DPRINT("Entry\n");

    *Result = NULL;
    DUIXmlParser* Parser = new DUIXmlParser;
    if (!Parser)
        return E_OUTOFMEMORY;

    HRESULT hr = Parser->Initialize();
    if (FAILED(hr))
    {
        DPRINT1("Failed to init Parser\n");
        if (ErrorCallback)
            ErrorCallback(L"DUIXmlParser::Initialize failed", L"", -1, ErrorContext);
        delete Parser;
        return hr;
    }

    Parser->m_GetSheetCallback = SheetCallback;
    Parser->m_GetSheetContext = SheetContext;
    Parser->m_ParseErrorCallback = ErrorCallback;
    Parser->m_ParseErrorContext = ErrorContext;
    *Result = Parser;
    return S_OK;
}

void
DUIXmlParser::Destroy()
{
    delete this;
}

long
DUIXmlParser::CreateElement(
    _In_ const wchar_t* ResId,
    _In_opt_ Element* Substitute,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    DUIParsePlayer* Player = NULL;

    /* Leave runs even when entering failed; it only acts for the owning thread */
    HRESULT hr = _EnterOnCurrentThread();
    if (FAILED(hr))
        goto Cleanup;

    if (m_ParsePlayers.empty())
    {
        hr = DUIParsePlayer::Create(this, &Player);
        if (FAILED(hr))
            goto Cleanup;
    }
    else
    {
        Player = m_ParsePlayers.front();
        m_ParsePlayers.pop_front();
    }

    m_ParsePlayers.push_back(Player);
    hr = Player->CreateElement(m_Recorder, ResId, Substitute, Parent, DeferCookie, Result);

Cleanup:
    _LeaveOnCurrentThread();
    return hr;
}

void
DUIXmlParser::EnableDesignMode()
{
}

GetSheetCallback
DUIXmlParser::GetGetSheetCallback()
{
    return m_GetSheetCallback;
}

HINSTANCE
DUIXmlParser::GetHInstance()
{
    return m_HInstance;
}

HINSTANCE
DUIXmlParser::GetResourceHInstance()
{
    return m_ResourceHInstance;
}

void*
DUIXmlParser::GetSheetContext()
{
    return m_GetSheetContext;
}

void
DUIXmlParser::SetDefaultHInstance(
    _In_opt_ HINSTANCE Module)
{
    m_HInstance = Module;
}

void
DUIXmlParser::SetGetSheetCallback(
    _In_opt_ GetSheetCallback Callback,
    _In_opt_ void* Context)
{
    m_GetSheetCallback = Callback;
    m_GetSheetContext = Context;
}

void
DUIXmlParser::SetParseErrorCallback(
    _In_opt_ ParseErrorCallback Callback,
    _In_opt_ void* Context)
{
    m_ParseErrorCallback = Callback;
    m_ParseErrorContext = Context;
}

void
DUIXmlParser::SetUnknownAttrCallback(
    _In_opt_ UnknownAttrCallback Callback,
    _In_opt_ void* Context)
{
    m_UnknownAttrCallback = Callback;
    m_UnknownAttrContext = Context;
}

long
DUIXmlParser::LookupElement(
    _In_ IXmlReader* Reader,
    _In_ const wchar_t* ElementName,
    _In_opt_ HINSTANCE Module,
    _Outptr_ IClassInfo** Result)
{
    return LookupElement(_GetLineInfo(Reader), ElementName, Module, Result);
}

long
DUIXmlParser::LookupElement(
    _In_ LINEINFO LineInfo,
    _In_ const wchar_t* ElementName,
    _In_opt_ HINSTANCE Module,
    _Outptr_ IClassInfo** Result)
{
    HRESULT hr = _EnterOnCurrentThread();
    if (FAILED(hr))
        return hr;

    IClassInfo* Class = GlobalCClassFactory->Get(ElementName, Module);
    if (!Class)
    {
        hr = ROSUI_E_UNKNOWN_ELEMENT_TYPE;
        SendParseError(L"Unknown element type", ElementName, LineInfo.LineNumber,
                       LineInfo.LinePosition, hr);

        /* TODO: check design mode */
        Class = GlobalCClassFactory->Get(L"UnknownElement", NULL);
    }

    *Result = Class;

    _LeaveOnCurrentThread();
    return hr;
}

long
DUIXmlParser::GetSheet(
    _In_ const wchar_t* SheetResId,
    _Outptr_ Value** Result)
{
    StyleSheet* Sheet = FindStyleSheet(SheetResId);

    *Result = NULL;
    if (!Sheet)
        return E_FAIL;

    *Result = Value::CreateStyleSheet(Sheet);
    return *Result ? S_OK : E_OUTOFMEMORY;
}

long
DUIXmlParser::SetPreprocessedXML(
    _In_z_ const wchar_t* Xml,
    _In_opt_ HINSTANCE Module,
    _In_opt_ HINSTANCE ResourceModule)
{
    HRESULT hr = S_OK;
    if (FAILED(_EnterOnCurrentThread()))
        return E_ILLEGAL_METHOD_CALL;

    m_HInstance = Module;
    m_ResourceHInstance = ResourceModule;

    /* TODO: use GetThemeAppProperties and IsAppThemed and check DWM composition */
    m_IsThemed = TRUE;

    SIZE_T XmlBytes = sizeof(*Xml) * lstrlenW(Xml);
    HGLOBAL XmlGlobal = GlobalAlloc(GMEM_MOVEABLE, XmlBytes);
    IXmlReader* Reader = NULL;
    hr = E_OUTOFMEMORY;
    if (XmlGlobal)
    {
        void* Data = GlobalLock(XmlGlobal);
        if (Data)
        {
            memcpy(Data, Xml, XmlBytes);
            GlobalUnlock(XmlGlobal);
            hr = CreateXmlReaderFromHGLOBAL(XmlGlobal, &Reader);
            if (SUCCEEDED(hr))
                hr = InitializeParserFromXmlLiteReader(Reader);
        }
    }

    if (FAILED(hr))
        SendParseError(L"Error parsing DUI-XML", L"", Reader, hr);
    m_XmlReader = NULL;
    if (Reader)
        Reader->Release();
    if (XmlGlobal)
        GlobalFree(XmlGlobal);

    _LeaveOnCurrentThread();
    return hr;
}

void
DUIXmlParser::SetUnavailableIcon(
    _In_opt_ HICON Icon)
{
}

long
DUIXmlParser::SetXML(
    _In_z_ const wchar_t* Xml,
    _In_opt_ HINSTANCE Module,
    _In_opt_ HINSTANCE ResourceModule)
{
    if (FAILED(_EnterOnCurrentThread()))
        return E_ILLEGAL_METHOD_CALL;

    HRESULT hr = S_OK;
    int XmlLength = lstrlenW(Xml);

    void* Buffer = PreprocessBuffer(Xml, XmlLength, FALSE);
    if (Buffer)
    {
        hr = SetPreprocessedXML(static_cast<const wchar_t*>(Buffer), Module, ResourceModule);
        if (hr == S_FALSE)
            hr = S_OK;
        delete[] static_cast<char*>(Buffer);
    }
    else
    {
        hr = E_OUTOFMEMORY;
    }

    _LeaveOnCurrentThread();
    return hr;
}

long
DUIXmlParser::SetXMLFromResource(
    _In_ UINT ResourceId,
    _In_opt_ HINSTANCE Module,
    _In_opt_ HINSTANCE ResourceModule)
{
    return SetXMLFromResource(reinterpret_cast<const wchar_t*>(static_cast<UINT_PTR>(ResourceId)),
                              Module, ResourceModule);
}

/* Result when the markup resource is missing or cannot be loaded */
static const HRESULT s_MarkupResourceMissing = (HRESULT)0x8004005A;

long
DUIXmlParser::SetXMLFromResource(
    _In_ const wchar_t* ResourceName,
    _In_opt_ HINSTANCE Module,
    _In_opt_ HINSTANCE ResourceModule)
{
    return SetXMLFromResource(ResourceName, (const wchar_t*)L"UIFILE", Module, ResourceModule);
}

long
DUIXmlParser::SetXMLFromResource(
    _In_ const wchar_t* ResourceName,
    _In_ const wchar_t* ResourceType,
    _In_opt_ HINSTANCE Module,
    _In_opt_ HINSTANCE ResourceModule)
{
    return _SetXMLFromResource(ResourceName, ResourceType, Module, ResourceModule, NULL);
}

/* Markup comes from Module while names in it resolve against DefaultModule */
long
DUIXmlParser::SetXMLFromResourceWithTheme(
    _In_ UINT ResourceId,
    _In_opt_ HINSTANCE Module,
    _In_opt_ HINSTANCE DefaultModule,
    _In_opt_ HINSTANCE ResourceModule)
{
    return _SetXMLFromResource((const wchar_t*)MAKEINTRESOURCEW(ResourceId),
                               (const wchar_t*)L"UIFILE",
                               Module,
                               ResourceModule,
                               DefaultModule);
}

void
DUIXmlParser::SetRootWindowForTheming(
    _In_opt_ HWND RootWindow)
{
    m_ThemeRootWindow = RootWindow;
}

long
DUIXmlParser::_SetXMLFromResource(
    _In_ const wchar_t* ResourceName,
    _In_ const wchar_t* ResourceType,
    _In_opt_ HINSTANCE Module,
    _In_opt_ HINSTANCE ResourceModule,
    _In_opt_ HINSTANCE DefaultModule)
{
    HRSRC Resource;
    HGLOBAL ResourceData;
    wchar_t* WideXml;
    HRESULT hr;

    hr = _EnterOnCurrentThread();
    if (FAILED(hr))
        return hr;

    m_HInstance = DefaultModule ? DefaultModule : Module;

    hr = s_MarkupResourceMissing;
    Resource = FindResourceW(Module, (LPCWSTR)ResourceName, (LPCWSTR)ResourceType);
    ResourceData = Resource ? LoadResource(Module, Resource) : NULL;
    if (ResourceData)
    {
        WideXml = RosuiResourceToWide(LockResource(ResourceData),
                                      SizeofResource(Module, Resource));
        if (WideXml)
        {
            hr = SetXML(WideXml, m_HInstance, ResourceModule);
            delete[] WideXml;
        }
        else
        {
            hr = E_OUTOFMEMORY;
        }
    }

    _LeaveOnCurrentThread();
    return hr;
}

/*
 * Gives every element in the tree that has a sheet of its own the sheet of the same resid
 * from this parser, so values such as gtc() follow the theme the parser was loaded under.
 * S_FALSE means some element kept its sheet.
 */
long
DUIXmlParser::UpdateSheets(
    _In_ Element* Root)
{
    HRESULT hr = _EnterOnCurrentThread();
    if (FAILED(hr))
        return hr;

    unsigned long DeferCookie = 0;
    Root->StartDefer(&DeferCookie);

    hr = S_FALSE;
    Value* OwnSheet = Root->GetValue(Element::SheetProp, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    if (OwnSheet)
    {
        StyleSheet* OldSheet = (OwnSheet->GetType() == (int)ValueType::Sheet) ? OwnSheet->GetStyleSheet() : NULL;
        const wchar_t* ResId = OldSheet ? OldSheet->GetSheetResid() : NULL;

        if (ResId)
        {
            StyleSheet* NewSheet = FindStyleSheet(ResId);
            Value* Supplied = NULL;

            if (!NewSheet && m_GetSheetCallback)
            {
                Supplied = m_GetSheetCallback(ResId, m_GetSheetContext);
                if (Supplied && Supplied->GetType() == (int)ValueType::Sheet)
                    NewSheet = Supplied->GetStyleSheet();
            }

            if (!NewSheet)
                hr = E_FAIL;
            else if (NewSheet == OldSheet)
                hr = S_OK;
            else
                hr = Root->SetSheet(NewSheet);

            if (Supplied)
                Supplied->Release();
        }
        OwnSheet->Release();
    }

    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children = Root->GetChildren(&ChildrenValue);
    if (Children)
    {
        for (UINT i = 0; i < Children->GetSize(); i++)
        {
            HRESULT ChildResult = UpdateSheets(Children->GetItem(i));

            if ((FAILED(ChildResult) || ChildResult == S_FALSE) && SUCCEEDED(hr))
                hr = ChildResult;
        }
    }
    if (ChildrenValue)
        ChildrenValue->Release();

    if (DeferCookie)
        Root->EndDefer(DeferCookie);
    _LeaveOnCurrentThread();
    return hr;
}

void
DUIXmlParser::_DestroyTables()
{
}

long
DUIXmlParser::_InitializeTables()
{
    _DestroyTables();
    return S_OK;
}

LINEINFO
DUIXmlParser::_GetLineInfo(
    _In_ IXmlReader* Reader)
{
    LINEINFO Info = { 0, 0 };
    Reader->GetLineNumber(&Info.LineNumber);
    Reader->GetLinePosition(&Info.LinePosition);
    return Info;
}

long
DUIXmlParser::_EnterOnCurrentThread()
{
    LONG Owner = InterlockedCompareExchange(&m_OwnerThreadId,
                                            static_cast<LONG>(GetCurrentThreadId()), 0);
    if (static_cast<DWORD>(Owner) == GetCurrentThreadId() || Owner == 0)
    {
        m_EnterCount++;
        return S_OK;
    }

    return E_ACCESSDENIED;
}

void
DUIXmlParser::_LeaveOnCurrentThread()
{
    if (static_cast<DWORD>(m_OwnerThreadId) != GetCurrentThreadId())
        return;

    m_EnterCount--;
    if (m_EnterCount == 0)
        InterlockedExchange(&m_OwnerThreadId, 0);
}

long
DUIXmlParser::AddRulesToStyleSheet(
    _In_ IXmlReader* Reader,
    _In_ StyleSheet* Sheet,
    _In_opt_ const wchar_t* ResId,
    _Inout_ void* ConditionStack)
{
    std::vector<SheetCond>* Conditions = static_cast<std::vector<SheetCond>*>(ConditionStack);
    StyleSheetImpl* SheetImpl = static_cast<StyleSheetImpl*>(Sheet);

    XmlNodeType NodeType;
    HRESULT hr = Reader->GetNodeType(&NodeType);
    if (FAILED(hr))
        return hr;

    LPCWSTR NodeName;
    hr = Reader->GetLocalName(&NodeName, NULL);
    if (FAILED(hr))
        return hr;

    /* Anything other than a condition element is a rule for that element type */
    ConditionType Condition = RosuiConditionFromName(NodeName);
    if (Condition == None)
    {
        if (NodeType != XmlNodeType_Element || !Reader->IsEmptyElement())
            return hr;

        CritSecLock Lock(Element::GetFactoryLock());

        IClassInfo* Class = NULL;
        hr = LookupElement(Reader, NodeName, m_ResourceHInstance, &Class);
        if (FAILED(hr))
        {
            /* Rules for classes that are not registered yet are skipped */
            DPRINT1("Skipping style rule for unregistered class %ws\n", NodeName);
            return S_OK;
        }

        std::vector<SheetDecl> Declarations;
        while (Reader->MoveToNextAttribute() == S_OK)
        {
            LPCWSTR AttributeName = NULL;
            LPCWSTR AttributeValue = NULL;
            if (FAILED(Reader->GetLocalName(&AttributeName, NULL)))
                break;
            if (FAILED(Reader->GetValue(&AttributeValue, NULL)))
                break;

            const PropertyInfo* Property = NULL;
            Value* PropertyValue = NULL;
            LINEINFO LineInfo = _GetLineInfo(Reader);
            GetPropValPairInfo(LineInfo, Class, AttributeName, AttributeValue, &Property,
                               &PropertyValue);

            if (Property && PropertyValue)
            {
                SheetDecl Declaration = { Property, PropertyValue };
                Declarations.push_back(Declaration);
            }
        }

        SheetImpl->AddStyleRule(Class, *Conditions, Declarations);
        return hr;
    }

    if (NodeType != XmlNodeType_Element || Reader->IsEmptyElement())
        return hr;

    /* Push each condition attribute so the nested rules inherit it, then pop them */
    size_t BaseConditionCount = Conditions->size();
    while (Reader->MoveToNextAttribute() == S_OK)
    {
        LPCWSTR AttributeName = NULL;
        LPCWSTR AttributeValue = NULL;
        if (FAILED(Reader->GetLocalName(&AttributeName, NULL)))
            return hr;
        if (FAILED(Reader->GetValue(&AttributeValue, NULL)))
            return hr;

        const wchar_t* NameCopy = NULL;
        const wchar_t* ValueCopy = NULL;
        HStrDup(AttributeName, &NameCopy);
        HStrDup(AttributeValue, &ValueCopy);

        SheetCond NewCondition = { static_cast<int>(Condition), NameCopy, ValueCopy };
        Conditions->push_back(NewCondition);
    }

    /* The walk stops on the read after the first end tag */
    bool SawEndElement = false;
    for (;;)
    {
        XmlNodeType ChildType;
        hr = Reader->Read(&ChildType);
        if (hr != S_OK || SawEndElement)
            break;

        if (ChildType == XmlNodeType_Element)
        {
            hr = AddRulesToStyleSheet(Reader, Sheet, ResId, ConditionStack);
            if (FAILED(hr))
                break;
        }
        else if (ChildType == XmlNodeType_EndElement)
        {
            SawEndElement = true;
        }
    }

    Conditions->resize(BaseConditionCount);
    return hr;
}

long
DUIXmlParser::CreateLayout(
    _In_ const ParserTools::ExprNode* Node,
    _In_ long (WINAPI* LayoutCreator)(_In_ int ParamCount,
                                      _In_reads_opt_(ParamCount) int* Params,
                                      _Outptr_ Value** Result))
{
    return S_OK;
}

long
DUIXmlParser::CreateStyleSheet(
    _In_ IXmlReader* Reader,
    _In_opt_ const wchar_t* ResId,
    _Outptr_ StyleSheet** Result)
{
    HRESULT hr = StyleSheet::Create(Result);
    if (FAILED(hr))
        return hr;

    /* The walk stops on the read after the first end tag */
    bool SawEndElement = false;
    for (;;)
    {
        XmlNodeType NodeType = XmlNodeType_None;
        hr = Reader->Read(&NodeType);
        if (hr != S_OK || SawEndElement)
            break;

        if (NodeType == XmlNodeType_Element)
        {
            std::vector<SheetCond> Conditions;
            hr = AddRulesToStyleSheet(Reader, *Result, ResId, &Conditions);
            if (FAILED(hr))
                break;
        }
        else if (NodeType == XmlNodeType_EndElement)
        {
            SawEndElement = true;
        }
    }

    return hr;
}

long
DUIXmlParser::CreateXmlReader(
    _Outptr_ IXmlReader** Result)
{
    if (!m_XmlLiteModule)
        GetXmlLiteDll(&m_XmlLiteModule);

    CreateXmlReaderProc CreateReader =
        reinterpret_cast<CreateXmlReaderProc>(GetProcAddress(m_XmlLiteModule, "CreateXmlReader"));

    return CreateReader(IID_IXmlReader, reinterpret_cast<void**>(Result), NULL);
}

long
DUIXmlParser::CreateXmlReaderFromHGLOBAL(
    _In_opt_ void* Xml,
    _Outptr_ IXmlReader** Result)
{
    HRESULT hr = E_OUTOFMEMORY;
    IStream* XmlStream = NULL;
    IXmlReader* Reader = NULL;
    IUnknown* ReaderInput = NULL;

    if (!Xml)
        return hr;

    hr = CreateStreamOnHGlobal(static_cast<HGLOBAL>(Xml), FALSE, &XmlStream);
    if (FAILED(hr))
        goto Cleanup;

    hr = CreateXmlReader(&Reader);
    if (FAILED(hr))
        goto Cleanup;

    hr = CreateXmlReaderInputWithEncodingName(XmlStream, L"UTF-16", &ReaderInput);
    if (FAILED(hr))
        goto Cleanup;

    hr = Reader->SetInput(ReaderInput);
    if (FAILED(hr))
        goto Cleanup;

    *Result = Reader;
    Reader = NULL;

Cleanup:
    if (ReaderInput)
        ReaderInput->Release();
    if (Reader)
        Reader->Release();
    if (XmlStream)
        XmlStream->Release();

    return hr;
}

HRESULT
DUIXmlParser::CreateXmlReaderInputWithEncodingName(
    _In_ IStream* Input,
    _In_z_ const wchar_t* EncodingName,
    _Outptr_ IUnknown** Result)
{
    if (!m_XmlLiteModule)
        GetXmlLiteDll(&m_XmlLiteModule);

    CreateXmlReaderInputWithEncodingNameProc CreateInput =
        reinterpret_cast<CreateXmlReaderInputWithEncodingNameProc>(
            GetProcAddress(m_XmlLiteModule, "CreateXmlReaderInputWithEncodingName"));

    return CreateInput(Input, NULL, EncodingName, FALSE, NULL, Result);
}

long
DUIXmlParser::GetParserCommon(
    _Outptr_ DUIXmlParser** Result)
{
    return S_OK;
}

StyleSheet*
DUIXmlParser::FindStyleSheet(
    _In_opt_ const wchar_t* ResId)
{
    if (!ResId)
        return NULL;

    for (ParsedSheet& Entry : m_StyleSheets)
    {
        if (Entry.ResId && !_wcsicmp(Entry.ResId, ResId))
            return Entry.Sheet;
    }

    return NULL;
}

long
DUIXmlParser::GetPropValPairInfo(
    _In_ IXmlReader* Reader,
    _In_ IClassInfo* Class,
    _In_opt_ const wchar_t* PropertyName,
    _In_opt_ const wchar_t* PropertyValue,
    _Out_ const PropertyInfo** ResultProperty,
    _Out_opt_ Value** ResultValue)
{
    return GetPropValPairInfo(_GetLineInfo(Reader), Class, PropertyName, PropertyValue,
                              ResultProperty, ResultValue);
}

long
DUIXmlParser::GetPropValPairInfo(
    _In_ LINEINFO Line,
    _In_ IClassInfo* Class,
    _In_opt_ const wchar_t* PropertyName,
    _In_opt_ const wchar_t* PropertyValue,
    _Out_ const PropertyInfo** ResultProperty,
    _Out_opt_ Value** ResultValue)
{
    /* Unknown properties are reported but still return success */
    MapPropertyNameToPropertyInfo(Line, Class, PropertyName, ResultProperty);

    if (!ResultValue)
        return S_OK;

    /* themeable(<themed>, <classic>) picks one argument by theme state, for any property */
    if (PropertyValue && RosuiHasPrefix(PropertyValue, L"themeable("))
    {
        const wchar_t* Args = PropertyValue + wcslen(L"themeable(");
        const wchar_t* Split = NULL;
        const wchar_t* End = NULL;
        int Depth = 0;

        for (const wchar_t* Cursor = Args; *Cursor; Cursor++)
        {
            if (*Cursor == L'(')
                Depth++;
            else if (*Cursor == L')' && Depth == 0)
            {
                End = Cursor;
                break;
            }
            else if (*Cursor == L')')
                Depth -= 1;
            else if (*Cursor == L',' && Depth == 0 && !Split)
                Split = Cursor;
        }

        if (Split && End)
        {
            bool IsThemed = IsAppThemed() && IsThemeActive();
            const wchar_t* Start = IsThemed ? Args : Split + 1;
            const wchar_t* Stop = IsThemed ? Split : End;

            while (Start < Stop && (*Start == L' ' || *Start == L'\t'))
                Start++;
            while (Stop > Start && (Stop[-1] == L' ' || Stop[-1] == L'\t'))
                Stop -= 1;

            std::wstring Chosen(Start, Stop - Start);
            return GetPropValPairInfo(Line, Class, PropertyName, Chosen.c_str(), ResultProperty, ResultValue);
        }
    }

    HINSTANCE ResourceModule = m_ResourceHInstance ? m_ResourceHInstance : m_HInstance;

    if (RosuiEquals(PropertyName, L"sheet"))
    {
        /* sheet="<resid>" names a sheet in this markup, or one the owner supplies */
        StyleSheet* Sheet = FindStyleSheet(PropertyValue);

        if (Sheet)
            *ResultValue = Value::CreateStyleSheet(Sheet);
        else if (m_GetSheetCallback)
            *ResultValue = m_GetSheetCallback(PropertyValue, m_GetSheetContext);
        else
            *ResultValue = NULL;
    }
    else if (RosuiEquals(PropertyName, L"content") && RosuiHasPrefix(PropertyValue, L"resstr("))
    {
        int StringId = _wtoi(PropertyValue + wcslen(L"resstr("));
        wchar_t Buffer[1024] = { 0 };

        int Length = LoadStringW(ResourceModule, StringId, Buffer, _countof(Buffer));
        *ResultValue = (Length > 0) ? Value::CreateString(Buffer, NULL) : NULL;
    }
    else if (RosuiEquals(PropertyName, L"content") && RosuiHasPrefix(PropertyValue, L"icon("))
    {
        *ResultValue = RosuiLoadIconContent(PropertyValue);
    }
    else if (RosuiHasPrefix(PropertyValue, L"graphic(") ||
             RosuiHasPrefix(PropertyValue, L"sgraphic("))
    {
        /* Image resources for backgrounds and content, e.g. "sgraphic(3001,7,...)" */
        *ResultValue = RosuiLoadGraphic(PropertyValue, ResourceModule);
    }
    else
    {
        *ResultValue = RosuiConvertAttribute(PropertyName, PropertyValue, m_ThemeRootWindow);
    }

    /* Class specific properties are converted by the value type they declare */
    if (!*ResultValue && *ResultProperty)
        *ResultValue = RosuiConvertByPropertyType(*ResultProperty, PropertyValue, m_ThemeRootWindow);

    return S_OK;
}

long
DUIXmlParser::GetValueParser(
    _Outptr_ ParserTools::ValueParser** Result)
{
    HRESULT hr = S_OK;

    if (!m_ValueParser)
        hr = ParserTools::ValueParser::Create(&m_ValueParser);

    *Result = m_ValueParser;
    return hr;
}

HRESULT
WINAPI
DUIXmlParser::GetXmlLiteDll(
    _Out_ HMODULE* Result)
{
    *Result = LoadLibraryW(L"xmllite.dll");
    return S_OK;
}

long
DUIXmlParser::Initialize()
{
    HRESULT hr = DUIParseRecorder::Create(this, &m_Recorder);
    if (FAILED(hr))
        return hr;

    /* TODO: create the dynamic arrays */
    return _InitializeTables();
}

long
DUIXmlParser::InitializeParserFromXmlLiteReader(
    _In_ IXmlReader* Reader)
{
    if (m_Recorder)
        m_Recorder->Reset();

    m_XmlReader = Reader;

    HRESULT hr = _InitializeTables();
    if (FAILED(hr))
        return hr;

    int Depth = 0;
    BOOL FoundRoot = FALSE;
    for (;;)
    {
        XmlNodeType NodeType;
        hr = Reader->Read(&NodeType);
        if (hr != S_OK)
            break;

        if (NodeType == XmlNodeType_EndElement)
        {
            Depth--;
            continue;
        }

        if (NodeType != XmlNodeType_Element)
            continue;

        BOOL IsEmpty = Reader->IsEmptyElement();
        Depth++;

        LPCWSTR ElementName = NULL;
        hr = Reader->GetLocalName(&ElementName, NULL);
        if (FAILED(hr))
        {
            SendParseError(L"Error parsing XML: Failed to get xml reader local name from the node",
                           NULL, Reader, hr);
            break;
        }

        if (Depth == 1)
        {
            if (FoundRoot)
                continue;

            FoundRoot = TRUE;
            if (wcscmp(ElementName, L"duixml"))
            {
                hr = E_INVALIDARG;
                SendParseError(L"Root node should be 'duixml'", NULL, Reader, hr);
                break;
            }

            continue;
        }

        /* Empty elements below the top level are counted out once here and once below */
        if (Depth != 2 && IsEmpty)
            Depth--;

        if (!wcscmp(ElementName, L"stylesheets"))
        {
            hr = ParseStyleSheets(Reader);
            if (FAILED(hr))
            {
                SendParseError(L"Error parsing style sheets", NULL, Reader, hr);
                break;
            }
        }
        else
        {
            hr = _RecordElementTrees(Reader);
            if (FAILED(hr))
            {
                SendParseError(L"Error parsing XML", NULL, Reader, hr);
                break;
            }
        }

        /* Element trees consume their own children and end tag */
        if (IsEmpty)
            Depth--;
        else
            Depth = 1;
    }

    return hr;
}

long
DUIXmlParser::_RecordElementTrees(
    _In_ IXmlReader* Reader)
{
    XmlNodeType NodeType;
    HRESULT hr = Reader->GetNodeType(&NodeType);
    if (FAILED(hr))
        return hr;

    LPCWSTR NodeName = NULL;
    hr = Reader->GetLocalName(&NodeName, NULL);
    if (FAILED(hr))
        return hr;

    BOOL IsEmpty = Reader->IsEmptyElement();

    LPCWSTR NodeNameCopy = NULL;
    hr = HStrDup(NodeName, &NodeNameCopy);
    if (FAILED(hr))
        return hr;

    /* Only top level elements with a resid are recorded */
    while (Reader->MoveToNextAttribute() == S_OK)
    {
        LPCWSTR AttributeName = NULL;
        hr = Reader->GetLocalName(&AttributeName, NULL);
        if (FAILED(hr) || _wcsicmp(AttributeName, L"resid"))
            continue;

        LPCWSTR ResId = NULL;
        hr = Reader->GetValue(&ResId, NULL);
        if (FAILED(hr))
            continue;

        hr = m_Recorder->RecordResId(ResId);
        if (hr == S_OK)
        {
            Reader->MoveToElement();
            return _RecordElementWithChildren(Reader, IsEmpty != FALSE,
                                             reinterpret_cast<wchar_t**>(
                                                 const_cast<LPWSTR>(NodeNameCopy)));
        }
        break;
    }

    delete[] NodeNameCopy;
    return hr;
}

long
DUIXmlParser::ParseStyleSheets(
    _In_ IXmlReader* Reader)
{
    /* Every non-empty element up to the first end tag must be a <style resid="..."> */
    for (;;)
    {
        XmlNodeType NodeType;
        HRESULT hr = Reader->Read(&NodeType);
        if (hr != S_OK || NodeType == XmlNodeType_EndElement)
            break;

        if (NodeType != XmlNodeType_Element || Reader->IsEmptyElement())
            continue;

        LPCWSTR ElementName = NULL;
        hr = Reader->GetLocalName(&ElementName, NULL);
        if (FAILED(hr))
            return hr;

        if (_wcsicmp(ElementName, L"style"))
        {
            SendParseError(L"Expected a style element", ElementName, Reader, E_FAIL);
            return E_FAIL;
        }

        LPCWSTR ResId = NULL;
        while ((hr = Reader->MoveToNextAttribute()) == S_OK)
        {
            LPCWSTR AttributeName;
            hr = Reader->GetLocalName(&AttributeName, NULL);
            if (FAILED(hr))
                break;

            if (_wcsicmp(AttributeName, L"resid"))
                continue;

            LPCWSTR AttributeValue;
            hr = Reader->GetValue(&AttributeValue, NULL);
            if (FAILED(hr))
                break;

            hr = HStrDup(AttributeValue, &ResId);
            if (FAILED(hr))
                return hr;
        }

        if (!ResId)
        {
            hr = ROSUI_E_MISSING_ATTRIBUTE;

            SendParseError(L"Style requires resid attribute", NULL, Reader, hr);
        }

        if (FAILED(hr))
            return hr;

        StyleSheet* Sheet = NULL;
        hr = CreateStyleSheet(Reader, ResId, &Sheet);
        if (FAILED(hr))
            return hr;

        /* Kept so sheet="<resid>" attributes can resolve to it */
        if (Sheet)
        {
            Sheet->SetSheetResid(ResId);
            ParsedSheet Entry = { ResId, Sheet };
            m_StyleSheets.push_back(Entry);
        }
        else
        {
            delete[] ResId;
        }
    }

    return S_OK;
}

bool
WINAPI
DUIXmlParser::IsThemeClassName(
    _In_opt_ const ParserTools::ExprNode* Node)
{
    return Node == NULL;
}

long
DUIXmlParser::MapPropertyEnumValue(
    _In_opt_ const EnumMap* Map,
    _In_ const wchar_t* Name,
    _Out_ int* Result)
{
    if (!Map)
        return ROSUI_E_ENUM_NOT_FOUND;

    /* FIXME: there is no end marker check, and the name field is compared as a string */
    for (;; Map++)
    {
        if (!_wcsicmp(reinterpret_cast<const wchar_t*>(Map->Name), Name))
        {
            *Result = Map->Value;
            return S_OK;
        }
    }
}

long
DUIXmlParser::MapPropertyNameToPropertyInfo(
    _In_ LINEINFO LineInfo,
    _In_ IClassInfo* Class,
    _In_opt_ const wchar_t* PropertyName,
    _Out_ const PropertyInfo** Result)
{
    *Result = NULL;

    /* Count the properties of the whole class chain, not only the leaf class */
    unsigned int PropertyCount = 0;
    for (IClassInfo* Walk = Class; Walk; Walk = Walk->GetBaseClass())
        PropertyCount += Walk->GetPICount();

    for (UINT i = 0; i != PropertyCount; i++)
    {
        const PropertyInfo* Property = Class->EnumPropertyInfo(i);

        /* Properties that are still stubs have no info */
        if (!Property)
            continue;

        if (!_wcsicmp(Property->Name, PropertyName))
        {
            *Result = Property;
            break;
        }
    }

    if (*Result)
        return S_OK;

    SendParseError(L"Unknown Property", PropertyName, LineInfo.LineNumber, LineInfo.LinePosition,
                   ROSUI_E_PROPERTY_NOT_FOUND);

    /* TODO: return ROSUI_E_PROPERTY_NOT_FOUND once every property is implemented */
    return S_OK;
}

long
DUIXmlParser::ParseARGBColor(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ unsigned long* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseArgs(
    _In_ const ParserTools::ExprNode* Node,
    _Out_writes_(ArgCount) ParsedArg* Args,
    _In_ unsigned int ArgCount,
    _In_z_ const char* ArgTypes)
{
    return S_OK;
}

long
DUIXmlParser::ParseAtomValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseBoolValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseColor(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ unsigned long* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseDFCFill(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseDTBFill(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseFillValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseFunction(
    _In_ const wchar_t* FunctionName,
    _In_ const ParserTools::ExprNode* Node,
    _Out_writes_(ArgCount) ParsedArg* Args,
    _In_ unsigned int ArgCount,
    _In_z_ const char* ArgTypes)
{
    return S_OK;
}

long
DUIXmlParser::ParseGTCColor(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ unsigned long* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseGTFStr(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseGTMarRect(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ LPRECT Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseGTMetInt(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ int* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseGradientFill(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseGraphicGraphic(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseGraphicHelper(
    _In_ bool IsScaled,
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseGraphicValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseIconGraphic(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseImageGraphic(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseIntValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    int Number = 0;
    ParseNumber(Node, &Number);
    return S_OK;
}

long
DUIXmlParser::ParseLayoutValue(
    _In_opt_ const ParserTools::ExprNode* Node)
{
    return S_OK;
}

long
DUIXmlParser::ParseLibrary(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ HINSTANCE* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseLiteral(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ const wchar_t** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseLiteralColor(
    _In_z_ const wchar_t* Text,
    _Out_ unsigned long* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseLiteralColorInt(
    _In_z_ const wchar_t* Text,
    _Out_ int* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseLiteralNumber(
    _In_z_ const wchar_t* Text,
    _Out_ int* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseMagnitude(
    _In_z_ const wchar_t* Text,
    _Out_ int* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseNumber(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ int* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParsePointValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseQuotedString(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ const wchar_t** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseRGBColor(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ unsigned long* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseRect(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ LPRECT Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseRectRect(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ LPRECT Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseRectValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseResStr(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseResid(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ const wchar_t** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseSGraphicGraphic(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseSGraphicHelper(
    _In_ bool IsScaled,
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseSizeValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseStringValue(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseSysMetricInt(
    _In_ const ParserTools::ExprNode* Node,
    _Out_ int* Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseSysMetricStr(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ Value** Result)
{
    return S_OK;
}

long
DUIXmlParser::ParseTheme(
    _In_ const ParserTools::ExprNode* Node,
    _Outptr_ void** Result)
{
    return S_OK;
}

int
WINAPI
DUIXmlParser::QuerySysMetric(
    _In_ int Index)
{
    return 0;
}

const wchar_t*
WINAPI
DUIXmlParser::QuerySysMetricStr(
    _In_ int Index,
    _Out_writes_(BufferLength) wchar_t* Buffer,
    _In_ unsigned int BufferLength)
{
    return NULL;
}

void
DUIXmlParser::ReturnValueParser(
    _In_ ParserTools::ValueParser* Parser)
{
    if (!m_ValueParser)
    {
        m_ValueParser = Parser;
        return;
    }

    /* FIXME: this frees the cached parser GetValueParser handed out */
    delete Parser;
    m_ValueParser = NULL;
}

void
DUIXmlParser::SendParseError(
    _In_ const wchar_t* Error,
    _In_opt_ const wchar_t* Detail,
    _In_ int Line,
    _In_ int Position,
    _In_ long Result)
{
    if (Detail)
    {
        DPRINT1("Error parsing XML: %ws (%ws) at line %d, position %d, hr 0x%lx\n",
                Error, Detail, Line, Position, Result);
    }
    else
    {
        DPRINT1("Error parsing XML: %ws at line %d, position %d, hr 0x%lx\n",
                Error, Line, Position, Result);
    }

    if (m_ParseErrorCallback)
        m_ParseErrorCallback(Error, Detail, Line, m_ParseErrorContext);
}

void
DUIXmlParser::SendParseError(
    _In_ const wchar_t* Error,
    _In_opt_ const wchar_t* Detail,
    _In_opt_ IXmlReader* Reader,
    _In_ long Result)
{
    UINT Line = static_cast<UINT>(-1);
    UINT Position = static_cast<UINT>(-1);

    if (Reader)
    {
        Reader->GetLineNumber(&Line);
        Reader->GetLinePosition(&Position);
    }

    SendParseError(Error, Detail, Line, Position, Result);
}

/* Records the layout factory and its parameters; replay makes the object per element */
long
DUIXmlParser::_RecordElementLayout(
    _In_ IXmlReader* Reader,
    _In_z_ const wchar_t* LayoutText)
{
    RosuiLayoutCreator Creator;
    std::vector<int> Params;
    LINEINFO Line = _GetLineInfo(Reader);
    HRESULT hr;

    if (!RosuiParseLayoutText(LayoutText, &Creator, &Params))
    {
        SendParseError(L"Unknown layout value", LayoutText, Reader, ROSUI_E_ENUM_NOT_FOUND);
        return S_OK;
    }

    hr = m_Recorder->CreateLayout(Line, Creator, (int)Params.size(),
                                  Params.empty() ? NULL : &Params[0]);
    if (FAILED(hr))
        return hr;

    return m_Recorder->SetComputedValue(Line, Element::LayoutProp());
}

long
DUIXmlParser::_RecordElementStyleSheet(
    _In_z_ const wchar_t* SheetResId,
    _In_ bool IsLocal)
{
    DPRINT1("TODO\n");
    return S_OK;
}

long
DUIXmlParser::_RecordElementWithChildren(
    _In_ IXmlReader* Reader,
    _In_ bool IsEmpty,
    _In_ wchar_t** ElementName)
{
    HRESULT hr = _RecordInstantiateElement(Reader, ElementName);
    if (FAILED(hr))
        return hr;

    if (!IsEmpty)
    {
        UINT ChildCount = 0;

        /* Record each child element up to this element's end tag */
        for (;;)
        {
            XmlNodeType NodeType;
            hr = Reader->Read(&NodeType);
            if (hr != S_OK)
                return FAILED(hr) ? hr : E_INVALIDARG;
            if (NodeType == XmlNodeType_EndElement)
                break;
            if (NodeType != XmlNodeType_Element)
                continue;

            LPCWSTR ChildName = NULL;
            hr = Reader->GetLocalName(&ChildName, NULL);
            if (FAILED(hr))
                return hr;

            LPCWSTR ChildNameCopy = NULL;
            hr = HStrDup(ChildName, &ChildNameCopy);
            if (FAILED(hr))
                return hr;

            hr = _RecordElementWithChildren(Reader, Reader->IsEmptyElement() != FALSE,
                                            reinterpret_cast<wchar_t**>(
                                                const_cast<LPWSTR>(ChildNameCopy)));
            if (FAILED(hr))
                return hr;

            ChildCount++;
        }

        if (ChildCount)
            hr = m_Recorder->AddArgs(_GetLineInfo(Reader));
    }

    if (FAILED(hr))
        return hr;

    return m_Recorder->PopToArgs(_GetLineInfo(Reader));
}

long
DUIXmlParser::_RecordInstantiateElement(
    _In_ IXmlReader* Reader,
    _In_ wchar_t** ElementName)
{
    LINEINFO Line = _GetLineInfo(Reader);

    HRESULT hr = m_Recorder->InstantiateElement(Line, ElementName);
    if (SUCCEEDED(hr))
        hr = _RecordSetElementProperties(Reader);

    return hr;
}

long
DUIXmlParser::_RecordSetElementProperties(
    _In_ IXmlReader* Reader)
{
    while (Reader->MoveToNextAttribute() == S_OK)
    {
        LPCWSTR AttributeName;
        if (FAILED(Reader->GetLocalName(&AttributeName, NULL)))
            break;

        if (!_wcsicmp(AttributeName, L"resid"))
            continue;

        LPCWSTR AttributeValue;
        if (FAILED(Reader->GetValue(&AttributeValue, NULL)))
            break;

        /* sheet is recorded like any value; replay resolves it to the StyleSheet */
        HRESULT hr;
        if (!_wcsicmp(AttributeName, L"layout"))
            hr = _RecordElementLayout(Reader, AttributeValue);
        else
            hr = _RecordSetValue(Reader, AttributeName, AttributeValue);
        if (FAILED(hr))
            return hr;
    }

    return S_OK;
}

long
DUIXmlParser::_RecordSetValue(
    _In_ IXmlReader* Reader,
    _In_z_ const wchar_t* AttributeName,
    _In_z_ const wchar_t* AttributeValue)
{
    LINEINFO Line = _GetLineInfo(Reader);
    return m_Recorder->SetValue(Line, AttributeName, AttributeValue);
}

void
DUIXmlParser::SetParseState(
    _In_ DUI_PARSE_STATE State)
{
}

template<typename T>
DUIXmlParser::FunctionDefinition<T>&
DUIXmlParser::FunctionDefinition<T>::operator=(
    _In_ const DUIXmlParser::FunctionDefinition<T>& Other)
{
    return *this;
}

const DUIXmlParser::FunctionDefinition<unsigned long>* __ptr32 const DUIXmlParser::s_fdClr = NULL;
const DUIXmlParser::FunctionDefinition<Value*>* __ptr32 const DUIXmlParser::s_fdFill = NULL;
const DUIXmlParser::FunctionDefinition<Value*>* __ptr32 const DUIXmlParser::s_fdGraphic = NULL;
const DUIXmlParser::FunctionDefinition<int>* __ptr32 const DUIXmlParser::s_fdInt = NULL;
const DUIXmlParser::FunctionDefinition<RECT>* __ptr32 const DUIXmlParser::s_fdRect = NULL;
const DUIXmlParser::FunctionDefinition<Value*>* __ptr32 const DUIXmlParser::s_fdString = NULL;

} // namespace DirectUI

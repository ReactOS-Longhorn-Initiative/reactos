/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: property, type, enumeration and target tables
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

/* TYPE_NONE keeps the type attribute mandatory; no known style shows which type these take */
static const SCHEMA_PROPERTY Properties[] =
{
    {     2, TYPE_NONE, FALSE, "DibData" },
    {     8, TYPE_NONE, FALSE, "GlyphDibData" },
    {   200, TYPE_ENUM, FALSE, "Enum" },
    {   201, TYPE_STRING, TRUE, "String" },
    {   202, TYPE_INT, TRUE, "Int" },
    {   203, TYPE_BOOL, TRUE, "Bool" },
    {   204, TYPE_COLOR, TRUE, "Color" },
    {   205, TYPE_MARGINS, TRUE, "Margins" },
    {   206, TYPE_FILENAME, TRUE, "Filename" },
    {   207, TYPE_SIZE, TRUE, "Size" },
    {   208, TYPE_POSITION, TRUE, "Position" },
    {   209, TYPE_RECT, TRUE, "Rect" },
    {   210, TYPE_FONT, TRUE, "Font" },
    {   211, TYPE_INTLIST, TRUE, "IntList" },
    {   212, TYPE_HBITMAP, FALSE, "HBitmap" },
    {   213, TYPE_DISKSTREAM, FALSE, "DiskStream" },
    {   214, TYPE_STREAM, FALSE, "Stream" },
    {   215, TYPE_BITMAPREF, FALSE, "BitmapRef" },
    {   216, TYPE_FLOAT, FALSE, "Float" },
    {   217, TYPE_FLOATLIST, FALSE, "FloatList" },
    {   401, TYPE_STRING, TRUE, "ColorSchemes" },
    {   402, TYPE_STRING, TRUE, "Sizes" },
    {   403, TYPE_INT, TRUE, "Charset" },
    {   600, TYPE_STRING, FALSE, "Name" },
    {   601, TYPE_STRING, TRUE, "DisplayName" },
    {   602, TYPE_STRING, TRUE, "ToolTip" },
    {   603, TYPE_STRING, TRUE, "Company" },
    {   604, TYPE_STRING, TRUE, "Author" },
    {   605, TYPE_STRING, TRUE, "Copyright" },
    {   606, TYPE_STRING, TRUE, "Url" },
    {   607, TYPE_STRING, TRUE, "Version" },
    {   608, TYPE_STRING, TRUE, "Description" },
    {   801, TYPE_FONT, TRUE, "CaptionFont" },
    {   802, TYPE_FONT, TRUE, "SmallCaptionFont" },
    {   803, TYPE_FONT, TRUE, "MenuFont" },
    {   804, TYPE_FONT, TRUE, "StatusFont" },
    {   805, TYPE_FONT, TRUE, "MsgBoxFont" },
    {   806, TYPE_FONT, TRUE, "IconTitleFont" },
    {   807, TYPE_FONT, FALSE, "Heading1Font" },
    {   808, TYPE_FONT, FALSE, "Heading2Font" },
    {   809, TYPE_FONT, FALSE, "BodyFont" },
    {  1001, TYPE_BOOL, TRUE, "FlatMenus" },
    {  1201, TYPE_SIZE, TRUE, "SizingBorderWidth" },
    {  1202, TYPE_SIZE, TRUE, "ScrollBarWidth" },
    {  1203, TYPE_SIZE, TRUE, "ScrollBarHeight" },
    {  1204, TYPE_SIZE, TRUE, "CaptionBarWidth" },
    {  1205, TYPE_SIZE, TRUE, "CaptionBarHeight" },
    {  1206, TYPE_SIZE, TRUE, "SmCaptionBarWidth" },
    {  1207, TYPE_SIZE, TRUE, "SmCaptionBarHeight" },
    {  1208, TYPE_SIZE, TRUE, "MenuBarWidth" },
    {  1209, TYPE_SIZE, TRUE, "MenuBarHeight" },
    {  1210, TYPE_SIZE, FALSE, "PaddedBorderWidth" },
    {  1301, TYPE_INT, TRUE, "MinColorDepth" },
    {  1401, TYPE_STRING, TRUE, "CssName" },
    {  1402, TYPE_STRING, TRUE, "XmlName" },
    {  1403, TYPE_STRING, FALSE, "LastUpdated" },
    {  1404, TYPE_STRING, FALSE, "Alias" },
    {  1601, TYPE_COLOR, TRUE, "Scrollbar" },
    {  1602, TYPE_COLOR, TRUE, "Background" },
    {  1603, TYPE_COLOR, TRUE, "ActiveCaption" },
    {  1604, TYPE_COLOR, TRUE, "InactiveCaption" },
    {  1605, TYPE_COLOR, TRUE, "Menu" },
    {  1606, TYPE_COLOR, TRUE, "Window" },
    {  1607, TYPE_COLOR, TRUE, "WindowFrame" },
    {  1608, TYPE_COLOR, TRUE, "MenuText" },
    {  1609, TYPE_COLOR, TRUE, "WindowText" },
    {  1610, TYPE_COLOR, TRUE, "CaptionText" },
    {  1611, TYPE_COLOR, TRUE, "ActiveBorder" },
    {  1612, TYPE_COLOR, TRUE, "InactiveBorder" },
    {  1613, TYPE_COLOR, TRUE, "AppWorkspace" },
    {  1614, TYPE_COLOR, TRUE, "Highlight" },
    {  1615, TYPE_COLOR, TRUE, "HighlightText" },
    {  1616, TYPE_COLOR, TRUE, "BtnFace" },
    {  1617, TYPE_COLOR, TRUE, "BtnShadow" },
    {  1618, TYPE_COLOR, TRUE, "GrayText" },
    {  1619, TYPE_COLOR, TRUE, "BtnText" },
    {  1620, TYPE_COLOR, TRUE, "InactiveCaptionText" },
    {  1621, TYPE_COLOR, TRUE, "BtnHighlight" },
    {  1622, TYPE_COLOR, TRUE, "DkShadow3D" },
    {  1623, TYPE_COLOR, TRUE, "Light3D" },
    {  1624, TYPE_COLOR, TRUE, "InfoText" },
    {  1625, TYPE_COLOR, TRUE, "InfoBk" },
    {  1626, TYPE_COLOR, TRUE, "ButtonAlternateFace" },
    {  1627, TYPE_COLOR, TRUE, "HotTracking" },
    {  1628, TYPE_COLOR, TRUE, "GradientActiveCaption" },
    {  1629, TYPE_COLOR, TRUE, "GradientInactiveCaption" },
    {  1630, TYPE_COLOR, TRUE, "MenuHilight" },
    {  1631, TYPE_COLOR, TRUE, "MenuBar" },
    {  1801, TYPE_INT, TRUE, "FromHue1" },
    {  1802, TYPE_INT, TRUE, "FromHue2" },
    {  1803, TYPE_INT, TRUE, "FromHue3" },
    {  1804, TYPE_INT, TRUE, "FromHue4" },
    {  1805, TYPE_INT, TRUE, "FromHue5" },
    {  1806, TYPE_INT, TRUE, "ToHue1" },
    {  1807, TYPE_INT, TRUE, "ToHue2" },
    {  1808, TYPE_INT, TRUE, "ToHue3" },
    {  1809, TYPE_INT, TRUE, "ToHue4" },
    {  1810, TYPE_INT, TRUE, "ToHue5" },
    {  2001, TYPE_COLOR, TRUE, "FromColor1" },
    {  2002, TYPE_COLOR, TRUE, "FromColor2" },
    {  2003, TYPE_COLOR, TRUE, "FromColor3" },
    {  2004, TYPE_COLOR, TRUE, "FromColor4" },
    {  2005, TYPE_COLOR, TRUE, "FromColor5" },
    {  2006, TYPE_COLOR, TRUE, "ToColor1" },
    {  2007, TYPE_COLOR, TRUE, "ToColor2" },
    {  2008, TYPE_COLOR, TRUE, "ToColor3" },
    {  2009, TYPE_COLOR, TRUE, "ToColor4" },
    {  2010, TYPE_COLOR, TRUE, "ToColor5" },
    {  2201, TYPE_BOOL, TRUE, "Transparent" },
    {  2202, TYPE_BOOL, TRUE, "AutoSize" },
    {  2203, TYPE_BOOL, TRUE, "BorderOnly" },
    {  2204, TYPE_BOOL, TRUE, "Composited" },
    {  2205, TYPE_BOOL, TRUE, "BgFill" },
    {  2206, TYPE_BOOL, TRUE, "GlyphTransparent" },
    {  2207, TYPE_BOOL, TRUE, "GlyphOnly" },
    {  2208, TYPE_BOOL, TRUE, "AlwaysShowSizingBar" },
    {  2209, TYPE_BOOL, TRUE, "MirrorImage" },
    {  2210, TYPE_BOOL, TRUE, "UniformSizing" },
    {  2211, TYPE_BOOL, TRUE, "IntegralSizing" },
    {  2212, TYPE_BOOL, TRUE, "SourceGrow" },
    {  2213, TYPE_BOOL, TRUE, "SourceShrink" },
    {  2214, TYPE_BOOL, FALSE, "DrawBorders" },
    {  2215, TYPE_BOOL, FALSE, "NoEtchedEffect" },
    {  2216, TYPE_BOOL, FALSE, "TextApplyOverlay" },
    {  2217, TYPE_BOOL, FALSE, "TextGlow" },
    {  2218, TYPE_BOOL, FALSE, "TextItalic" },
    {  2219, TYPE_BOOL, FALSE, "CompositedOpaque" },
    {  2220, TYPE_BOOL, FALSE, "LocalizedMirrorImage" },
    {  2401, TYPE_INT, TRUE, "ImageCount" },
    {  2402, TYPE_INT, TRUE, "AlphaLevel" },
    {  2403, TYPE_INT, TRUE, "BorderSize" },
    {  2404, TYPE_INT, TRUE, "RoundCornerWidth" },
    {  2405, TYPE_INT, TRUE, "RoundCornerHeight" },
    {  2406, TYPE_INT, TRUE, "GradientRatio1" },
    {  2407, TYPE_INT, TRUE, "GradientRatio2" },
    {  2408, TYPE_INT, TRUE, "GradientRatio3" },
    {  2409, TYPE_INT, TRUE, "GradientRatio4" },
    {  2410, TYPE_INT, TRUE, "GradientRatio5" },
    {  2411, TYPE_INT, TRUE, "ProgressChunkSize" },
    {  2412, TYPE_INT, TRUE, "ProgressSpaceSize" },
    {  2413, TYPE_INT, TRUE, "Saturation" },
    {  2414, TYPE_INT, TRUE, "TextBorderSize" },
    {  2415, TYPE_INT, TRUE, "AlphaThreshold" },
    {  2416, TYPE_SIZE, TRUE, "Width" },
    {  2417, TYPE_SIZE, TRUE, "Height" },
    {  2418, TYPE_INT, TRUE, "GlyphIndex" },
    {  2419, TYPE_INT, TRUE, "TrueSizeStretchMark" },
    {  2420, TYPE_INT, TRUE, "MinDpi1" },
    {  2421, TYPE_INT, TRUE, "MinDpi2" },
    {  2422, TYPE_INT, TRUE, "MinDpi3" },
    {  2423, TYPE_INT, TRUE, "MinDpi4" },
    {  2424, TYPE_INT, TRUE, "MinDpi5" },
    {  2425, TYPE_INT, FALSE, "TextGlowSize" },
    {  2426, TYPE_INT, FALSE, "FramesPerSecond" },
    {  2427, TYPE_INT, FALSE, "PixelsPerFrame" },
    {  2428, TYPE_INT, FALSE, "AnimationDelay" },
    {  2429, TYPE_INT, FALSE, "GlowIntensity" },
    {  2430, TYPE_INT, FALSE, "Opacity" },
    {  2431, TYPE_INT, FALSE, "ColorizationColor" },
    {  2432, TYPE_INT, FALSE, "ColorizationOpacity" },
    {  2433, TYPE_INT, FALSE, "MinDpi6" },
    {  2434, TYPE_INT, FALSE, "MinDpi7" },
    {  2601, TYPE_FONT, TRUE, "GlyphFont" },
    {  3001, TYPE_FILENAME, TRUE, "ImageFile" },
    {  3002, TYPE_FILENAME, TRUE, "ImageFile1" },
    {  3003, TYPE_FILENAME, TRUE, "ImageFile2" },
    {  3004, TYPE_FILENAME, TRUE, "ImageFile3" },
    {  3005, TYPE_FILENAME, TRUE, "ImageFile4" },
    {  3006, TYPE_FILENAME, TRUE, "ImageFile5" },
    {  3007, TYPE_FILENAME, TRUE, "StockImageFile" },
    {  3008, TYPE_FILENAME, TRUE, "GlyphImageFile" },
    {  3009, TYPE_FILENAME, FALSE, "ImageFile6" },
    {  3010, TYPE_FILENAME, FALSE, "ImageFile7" },
    {  3201, TYPE_STRING, TRUE, "Text" },
    {  3202, TYPE_STRING, FALSE, "ClassicValue" },
    {  3401, TYPE_POSITION, TRUE, "Offset" },
    {  3402, TYPE_POSITION, TRUE, "TextShadowOffset" },
    {  3403, TYPE_POSITION, TRUE, "MinSize" },
    {  3404, TYPE_POSITION, TRUE, "MinSize1" },
    {  3405, TYPE_POSITION, TRUE, "MinSize2" },
    {  3406, TYPE_POSITION, TRUE, "MinSize3" },
    {  3407, TYPE_POSITION, TRUE, "MinSize4" },
    {  3408, TYPE_POSITION, TRUE, "MinSize5" },
    {  3409, TYPE_POSITION, TRUE, "NormalSize" },
    {  3410, TYPE_POSITION, FALSE, "MinSize6" },
    {  3411, TYPE_POSITION, FALSE, "MinSize7" },
    {  3601, TYPE_MARGINS, TRUE, "SizingMargins" },
    {  3602, TYPE_MARGINS, TRUE, "ContentMargins" },
    {  3603, TYPE_MARGINS, TRUE, "CaptionMargins" },
    {  3801, TYPE_COLOR, TRUE, "BorderColor" },
    {  3802, TYPE_COLOR, TRUE, "FillColor" },
    {  3803, TYPE_COLOR, TRUE, "TextColor" },
    {  3804, TYPE_COLOR, TRUE, "EdgeLightColor" },
    {  3805, TYPE_COLOR, TRUE, "EdgeHighlightColor" },
    {  3806, TYPE_COLOR, TRUE, "EdgeShadowColor" },
    {  3807, TYPE_COLOR, TRUE, "EdgeDkShadowColor" },
    {  3808, TYPE_COLOR, TRUE, "EdgeFillColor" },
    {  3809, TYPE_COLOR, TRUE, "TransparentColor" },
    {  3810, TYPE_COLOR, TRUE, "GradientColor1" },
    {  3811, TYPE_COLOR, TRUE, "GradientColor2" },
    {  3812, TYPE_COLOR, TRUE, "GradientColor3" },
    {  3813, TYPE_COLOR, TRUE, "GradientColor4" },
    {  3814, TYPE_COLOR, TRUE, "GradientColor5" },
    {  3815, TYPE_COLOR, TRUE, "ShadowColor" },
    {  3816, TYPE_COLOR, TRUE, "GlowColor" },
    {  3817, TYPE_COLOR, TRUE, "TextBorderColor" },
    {  3818, TYPE_COLOR, TRUE, "TextShadowColor" },
    {  3819, TYPE_COLOR, TRUE, "GlyphTextColor" },
    {  3820, TYPE_COLOR, TRUE, "GlyphTransparentColor" },
    {  3821, TYPE_COLOR, TRUE, "FillColorHint" },
    {  3822, TYPE_COLOR, TRUE, "BorderColorHint" },
    {  3823, TYPE_COLOR, TRUE, "AccentColorHint" },
    {  3824, TYPE_COLOR, FALSE, "TextColorHint" },
    {  3825, TYPE_COLOR, FALSE, "Heading1TextColor" },
    {  3826, TYPE_COLOR, FALSE, "Heading2TextColor" },
    {  3827, TYPE_COLOR, FALSE, "BodyTextColor" },
    {  4001, TYPE_ENUM, TRUE, "BgType" },
    {  4002, TYPE_ENUM, TRUE, "BorderType" },
    {  4003, TYPE_ENUM, TRUE, "FillType" },
    {  4004, TYPE_ENUM, TRUE, "SizingType" },
    {  4005, TYPE_ENUM, TRUE, "HAlign" },
    {  4006, TYPE_ENUM, TRUE, "ContentAlignment" },
    {  4007, TYPE_ENUM, TRUE, "VAlign" },
    {  4008, TYPE_ENUM, TRUE, "OffsetType" },
    {  4009, TYPE_ENUM, TRUE, "IconEffect" },
    {  4010, TYPE_ENUM, TRUE, "TextShadowType" },
    {  4011, TYPE_ENUM, TRUE, "ImageLayout" },
    {  4012, TYPE_ENUM, TRUE, "GlyphType" },
    {  4013, TYPE_ENUM, TRUE, "ImageSelectType" },
    {  4014, TYPE_ENUM, TRUE, "GlyphFontSizingType" },
    {  4015, TYPE_ENUM, TRUE, "TrueSizeScalingType" },
    {  5001, TYPE_BOOL, TRUE, "UserPicture" },
    {  5002, TYPE_RECT, TRUE, "DefaultPaneSize" },
    {  5003, TYPE_COLOR, TRUE, "BlendColor" },
    {  5004, TYPE_RECT, FALSE, "CustomSplitRect" },
    {  5005, TYPE_RECT, FALSE, "AnimationButtonRect" },
    {  5006, TYPE_INT, FALSE, "AnimationDuration" },
    {  5100, TYPE_SIMPLIFIEDIMAGETYPE, FALSE, "SimplifiedImage" },
    {  5101, TYPE_SIMPLIFIEDIMAGETYPE, FALSE, "HcSimplifiedImage" },
    {  5102, TYPE_ENUM, FALSE, "HcGlyphBgColor" },
    {  5103, TYPE_SIMPLIFIEDIMAGETYPE, FALSE, "HcSimplifiedImage2" },
    {  5105, TYPE_SIMPLIFIEDIMAGETYPE, FALSE, "HcSimplifiedImage3" },
    {  5107, TYPE_MARGINS, FALSE, "TransparentMargins" },
    {  5110, TYPE_HCCOLOR, FALSE, "HcBorderColor" },
    {  5111, TYPE_HCCOLOR, FALSE, "HcFillColor" },
    {  5112, TYPE_HCCOLOR, FALSE, "HcTextColor" },
    {  5113, TYPE_HCCOLOR, FALSE, "HcEdgeHighlightColor" },
    {  5114, TYPE_HCCOLOR, FALSE, "HcEdgeShadowColor" },
    {  5115, TYPE_HCCOLOR, FALSE, "HcTextBorderColor" },
    {  5116, TYPE_HCCOLOR, FALSE, "HcTextShadowColor" },
    {  5117, TYPE_HCCOLOR, FALSE, "HcGlowColor" },
    {  5118, TYPE_HCCOLOR, FALSE, "HcHeading1TextColor" },
    {  5119, TYPE_HCCOLOR, FALSE, "HcHeading2TextColor" },
    {  5120, TYPE_HCCOLOR, FALSE, "HcBodyTextColor" },
    {  5121, TYPE_HCCOLOR, FALSE, "HcGlyphColor" },
    {  5122, TYPE_HCCOLOR, FALSE, "HcHotTracking" },
    {  5128, TYPE_NONE, FALSE, "PpiPlateau1" },
    {  5129, TYPE_NONE, FALSE, "PpiPlateau2" },
    {  5130, TYPE_NONE, FALSE, "PpiPlateau3" },
    {  5131, TYPE_NONE, FALSE, "ImagePlateau1" },
    {  5132, TYPE_NONE, FALSE, "ImagePlateau2" },
    {  5133, TYPE_NONE, FALSE, "ImagePlateau3" },
    {  5134, TYPE_NONE, FALSE, "GlyphImagePlateau1" },
    {  5135, TYPE_NONE, FALSE, "GlyphImagePlateau2" },
    {  5136, TYPE_NONE, FALSE, "GlyphImagePlateau3" },
    {  5137, TYPE_NONE, FALSE, "ContentMarginsPlateau1" },
    {  5138, TYPE_NONE, FALSE, "ContentMarginsPlateau2" },
    {  5139, TYPE_NONE, FALSE, "ContentMarginsPlateau3" },
    {  5140, TYPE_NONE, FALSE, "SizingMarginsPlateau1" },
    {  5141, TYPE_NONE, FALSE, "SizingMarginsPlateau2" },
    {  5142, TYPE_NONE, FALSE, "SizingMarginsPlateau3" },
    {  5143, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedImageFile" },
    {  5144, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedImageFile1" },
    {  5145, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedImageFile2" },
    {  5146, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedImageFile3" },
    {  5147, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedImageFile4" },
    {  5148, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedImageFile5" },
    {  5149, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedGlyphImageFile" },
    {  5152, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedImageFile6" },
    {  5153, TYPE_COMPOSEDIMAGETYPE, FALSE, "ComposedImageFile7" },
    {  6000, TYPE_INTLIST, FALSE, "TransitionDurations" },
    {  7001, TYPE_HBITMAP, FALSE, "ScaledBackground" },
    {  8000, TYPE_DISKSTREAM, FALSE, "AtlasImage" },
    {  8001, TYPE_STRING, FALSE, "AtlasInputImage" },
    {  8002, TYPE_RECT, FALSE, "AtlasRect" },
    { 20000, TYPE_STORYBOARD, FALSE, "Animation" },
    { 20100, TYPE_CUBICBEZIER, FALSE, "TimingFunction" },
};

/* Value names in value order, from the vssym32.h enumerations */
static const struct
{
    LONG Symbol;
    PCSTR Names;
} Enumerations[] =
{
    { 4001, "ImageFile BorderFill None" },
    { 4002, "Rect RoundRect Ellipse" },
    { 4003, "Solid VertGradient HorzGradient RadialGradient TileImage" },
    { 4004, "TrueSize Stretch Tile" },
    { 4005, "Left Center Right" },
    { 4006, "Left Center Right" },
    { 4007, "Top Center Bottom" },
    { 4008, "TopLeft TopRight TopMiddle BottomLeft BottomRight BottomMiddle MiddleLeft MiddleRight LeftOfCaption RightOfCaption LeftOfLastButton RightOfLastButton AboveLastButton BelowLastButton" },
    { 4009, "None Glow Shadow Pulse Alpha" },
    { 4010, "None Single Continuous" },
    { 4011, "Vertical Horizontal" },
    { 4012, "None ImageGlyph FontGlyph" },
    { 4013, "None Size Dpi" },
    { 4014, "None Size Dpi" },
    { 4015, "None Size Dpi" },
};

/* In the order uxtheme maps the index to a system color */
static PCSTR const HighContrastNames[] =
{
    "ActiveCaption", "CaptionText", "BtnFace", "BtnText", "Desktop", "GrayText", "HotLight",
    "InactiveCaption", "InactiveCaptionText", "Highlight", "HighlightText", "Window", "WindowText"
};

static const struct
{
    LONG Type;
    PCSTR Name;
} Types[] =
{
    { TYPE_ENUM, "ENUM" },
    { TYPE_STRING, "STRING" },
    { TYPE_INT, "INT" },
    { TYPE_BOOL, "BOOL" },
    { TYPE_COLOR, "COLOR" },
    { TYPE_MARGINS, "MARGINS" },
    { TYPE_FILENAME, "FILENAME" },
    { TYPE_SIZE, "SIZE" },
    { TYPE_POSITION, "POSITION" },
    { TYPE_RECT, "RECT" },
    { TYPE_FONT, "FONT" },
    { TYPE_INTLIST, "INTLIST" },
    { TYPE_HBITMAP, "HBITMAP" },
    { TYPE_DISKSTREAM, "DISKSTREAM" },
    { TYPE_STREAM, "STREAM" },
    { TYPE_BITMAPREF, "BITMAPREF" },
    { TYPE_FLOAT, "FLOAT" },
    { TYPE_FLOATLIST, "FLOATLIST" },
    { TYPE_SIMPLIFIEDIMAGETYPE, "SIMPLIFIEDIMAGETYPE" },
    { TYPE_HCCOLOR, "HCCOLOR" },
    { TYPE_BITMAPIMAGETYPE, "BITMAPIMAGETYPE" },
    { TYPE_COMPOSEDIMAGETYPE, "COMPOSEDIMAGETYPE" },
};

/* Value counts match uxtheme's transform table */
static const SCHEMA_TRANSFORM Transforms[] =
{
    { 0, 6, "Translate2D" },
    { 1, 6, "Scale2D" },
    { 2, 2, "Opacity" },
    { 3, 8, "Clip" },
    { 256, 6, "Transform256" },
    { 257, 6, "Transform257" },
    { 258, 9, "Transform258" },
    { 259, 9, "Transform259" },
    { 260, 9, "Rotate3D" },
};

const SCHEMA_FLAG StoryboardFlags[] =
{
    { 0x01, "HasStagger" },
    { 0x02, "RtlAware" },
    { 0x04, "AllowCollection" },
    { 0x08, "HasBackground" },
    { 0x10, "HasPerspective" },
    { 0, NULL }
};

const SCHEMA_FLAG TransformFlags[] =
{
    { 0x1, "TargetValues_User" },
    { 0x2, "HasInitialValues" },
    { 0x4, "HasOriginValues" },
    { 0, NULL }
};

/* The first name of a machine is the one written back */
static const struct
{
    USHORT Machine;
    PCSTR Name;
} Machines[] =
{
    { 0x014C, "i386" },
    { 0x014C, "x86" },
    { 0x8664, "amd64" },
    { 0x8664, "x64" },
    { 0x8664, "arm64ec" },
    { 0x01C4, "arm" },
    { 0xAA64, "arm64" },
};

static const struct
{
    ULONG Target;
    PCSTR Name;
} Targets[] =
{
    { TARGET_XP, "xp" },
    { TARGET_WIN2003, "win2003" },
    { TARGET_VISTA, "vista" },
    { TARGET_WIN7, "win7" },
    { TARGET_WIN8, "win8" },
    { TARGET_WIN81, "win81" },
    { TARGET_WIN10, "win10" },
};

PCSCHEMA_PROPERTY
FindProperty(
    _In_ LONG Symbol)
{
    ULONG i;

    for (i = 0; i < ARRAYSIZE(Properties); i++)
    {
        if (Properties[i].Symbol == Symbol)
            return &Properties[i];
    }
    return NULL;
}

PCSCHEMA_PROPERTY
FindPropertyByName(
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < ARRAYSIZE(Properties); i++)
    {
        if (!CompareNoCase(Properties[i].Name, Name))
            return &Properties[i];
    }
    return NULL;
}

/** Returns the name of a symbol, or its number as text when it has none. */
PCSTR
GetSymbolName(
    _In_ LONG Symbol)
{
    PCSCHEMA_PROPERTY Property = FindProperty(Symbol);

    return Property ? Property->Name : FormatString("%d", (int)Symbol);
}

PCSTR
GetTypeName(
    _In_ LONG Type)
{
    ULONG i;

    for (i = 0; i < ARRAYSIZE(Types); i++)
    {
        if (Types[i].Type == Type)
            return Types[i].Name;
    }
    return FormatString("%d", (int)Type);
}

/** Returns the primitive type with a name, or TYPE_NONE. */
LONG
FindType(
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < ARRAYSIZE(Types); i++)
    {
        if (!CompareNoCase(Types[i].Name, Name))
            return Types[i].Type;
    }
    return TYPE_NONE;
}

/** Walks the value names of an enumeration, separated by spaces in the table. */
static
BOOLEAN
SearchEnumeration(
    _In_z_ PCSTR Names,
    _In_opt_z_ PCSTR Name,
    _Inout_ PLONG Value,
    _Out_ PSTR *Found)
{
    LONG Index = 0;

    while (*Names)
    {
        SIZE_T Length = strcspn(Names, " ");
        PSTR Current = CopyRange(Names, Length);

        if (Name ? !CompareNoCase(Current, Name) : Index == *Value)
        {
            *Value = Index;
            *Found = Current;
            return TRUE;
        }
        Names += Length;
        if (*Names)
            Names++;
        Index++;
    }
    return FALSE;
}

/** Returns the name of an enumeration value, or NULL. */
PCSTR
GetEnumName(
    _In_ LONG Symbol,
    _In_ LONG Value)
{
    PSTR Found;
    ULONG i;

    if (Symbol == SYMBOL_HCGLYPHBGCOLOR)
        return GetHighContrastName((ULONG)Value);
    for (i = 0; i < ARRAYSIZE(Enumerations); i++)
    {
        if (Enumerations[i].Symbol == Symbol)
            return SearchEnumeration(Enumerations[i].Names, NULL, &Value, &Found) ? Found : NULL;
    }
    return NULL;
}

BOOLEAN
FindEnumValue(
    _In_ LONG Symbol,
    _In_z_ PCSTR Name,
    _Out_ PLONG Value)
{
    PSTR Found;
    ULONG i;

    *Value = 0;
    if (Symbol == SYMBOL_HCGLYPHBGCOLOR)
        return FindHighContrastColor(Name, Value);
    for (i = 0; i < ARRAYSIZE(Enumerations); i++)
    {
        if (Enumerations[i].Symbol == Symbol)
            return SearchEnumeration(Enumerations[i].Names, Name, Value, &Found);
    }
    return FALSE;
}

PCSTR
GetHighContrastName(
    _In_ ULONG Index)
{
    return Index < ARRAYSIZE(HighContrastNames) ? HighContrastNames[Index] : NULL;
}

BOOLEAN
FindHighContrastColor(
    _In_z_ PCSTR Name,
    _Out_ PLONG Index)
{
    ULONG i;

    *Index = 0;
    for (i = 0; i < ARRAYSIZE(HighContrastNames); i++)
    {
        if (!CompareNoCase(HighContrastNames[i], Name))
        {
            *Index = (LONG)i;
            return TRUE;
        }
    }
    return FALSE;
}

PCSCHEMA_TRANSFORM
FindTransform(
    _In_ ULONG Id)
{
    ULONG i;

    for (i = 0; i < ARRAYSIZE(Transforms); i++)
    {
        if (Transforms[i].Id == Id)
            return &Transforms[i];
    }
    return NULL;
}

PCSCHEMA_TRANSFORM
FindTransformByName(
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < ARRAYSIZE(Transforms); i++)
    {
        if (!CompareNoCase(Transforms[i].Name, Name))
            return &Transforms[i];
    }
    return NULL;
}

/**
 * Finds the names of a class.
 *
 * @param ClassName  Class name; an application prefix ("Explorer::") and the "Style" suffix of the
 *                   AeroStyle.xml classes are ignored.
 * @return The names, or NULL when the class has none.
 */
PCSCHEMA_CLASS
FindSchemaClass(
    _In_z_ PCSTR ClassName)
{
    PCSTR Separator;
    SIZE_T Length;
    PSTR Trimmed;
    ULONG i, Pass;

    while ((Separator = strstr(ClassName, "::")) != NULL)
        ClassName = Separator + 2;
    Length = strlen(ClassName);
    Trimmed = CopyString(ClassName);
    for (Pass = 0; Pass < 2; Pass++)
    {
        for (i = 0; i < SchemaClassCount; i++)
        {
            if (!CompareNoCase(SchemaClasses[i].Name, Trimmed))
                return &SchemaClasses[i];
        }
        if (Length <= 5 || CompareNoCase(ClassName + Length - 5, "Style"))
            break;
        Trimmed[Length - 5] = ANSI_NULL;
    }
    return NULL;
}

/** Returns the number of a part, or 0. */
LONG
FindPartByName(
    _In_ PCSCHEMA_CLASS Class,
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < Class->NameCount; i++)
    {
        if (Class->Names[i].Part > 0 && !Class->Names[i].State &&
            !CompareNoCase(Class->Names[i].Name, Name))
        {
            return Class->Names[i].Part;
        }
    }
    return 0;
}

/** Returns the number of a state, or 0. The states of the part win over the ones of the class. */
LONG
FindStateByName(
    _In_ PCSCHEMA_CLASS Class,
    _In_ LONG Part,
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < Class->NameCount; i++)
    {
        PCSCHEMA_NAME Entry = &Class->Names[i];

        /* The class wide names sort last */
        if ((Entry->Part == Part || Entry->Part == PART_ANY) && Entry->State &&
            !CompareNoCase(Entry->Name, Name))
        {
            return Entry->State;
        }
    }
    return 0;
}

/**
 * Returns the name of a part or state.
 *
 * @param State  State number, 0 for the name of the part.
 * @param Flags  NAME_IN_SDK, NAME_IN_XP or both; a name with any of them matches.
 * @return The name, or NULL.
 */
PCSTR
GetSchemaName(
    _In_ PCSCHEMA_CLASS Class,
    _In_ LONG Part,
    _In_ LONG State,
    _In_ ULONG Flags)
{
    ULONG i;

    for (i = 0; i < Class->NameCount; i++)
    {
        PCSCHEMA_NAME Entry = &Class->Names[i];

        if ((Entry->Part == Part || Entry->Part == PART_ANY) && Entry->State == State &&
            (Entry->Flags & Flags))
        {
            return Entry->Name;
        }
    }
    return NULL;
}

/** TRUE when a FILENAME value of this symbol is an IMAGE resource. */
BOOLEAN
IsImageSymbol(
    _In_ LONG Symbol)
{
    return Symbol >= SYMBOL_FIRST_IMAGE && Symbol <= SYMBOL_LAST_IMAGE;
}

BOOLEAN
FindMachine(
    _In_z_ PCSTR Name,
    _Out_ PUSHORT Machine)
{
    ULONG i;

    *Machine = 0;
    for (i = 0; i < ARRAYSIZE(Machines); i++)
    {
        if (!CompareNoCase(Machines[i].Name, Name))
        {
            *Machine = Machines[i].Machine;
            return TRUE;
        }
    }
    return FALSE;
}

PCSTR
GetMachineName(
    _In_ USHORT Machine)
{
    ULONG i;

    for (i = 0; i < ARRAYSIZE(Machines); i++)
    {
        if (Machines[i].Machine == Machine)
            return Machines[i].Name;
    }
    return "amd64";
}

/** Reads a target name such as "win7", or a number in the DLL_EXPORT_VERSION form. */
BOOLEAN
ParseTarget(
    _In_z_ PCSTR Name,
    _Out_ PULONG Target)
{
    LONGLONG Value;
    ULONG i;

    *Target = 0;
    for (i = 0; i < ARRAYSIZE(Targets); i++)
    {
        if (!CompareNoCase(Targets[i].Name, Name))
        {
            *Target = Targets[i].Target;
            return TRUE;
        }
    }
    if (!TryParseInteger(Name, &Value) || Value < TARGET_XP || Value > 0xFFFF)
        return FALSE;
    *Target = (ULONG)Value;
    return TRUE;
}

/*
 * PROJECT:     ReactOS Property System
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Built-in shell property metadata
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <initguid.h>
#include <propkey.h>
#include "resource.h"

typedef struct
{
    PROPDESC_DISPLAYTYPE Display;
    SHCOLSTATEF Column;
    PROPDESC_GROUPING_RANGE Grouping;
    PROPDESC_RELATIVEDESCRIPTION_TYPE Relative;
    PROPDESC_SORTDESCRIPTION Sort;
    PROPDESC_AGGREGATION_TYPE Aggregation;
    PROPDESC_CONDITION_TYPE Condition;
    CONDITION_OPERATION Operation;
} PROPERTY_BEHAVIOR;

typedef struct
{
    const PROPERTYKEY *Key;
    PCWSTR Name;
    PCWSTR Alias;
    VARTYPE Type;
    PROPDESC_TYPE_FLAGS Flags;
    PROPDESC_VIEW_FLAGS View;
    UINT Width;
    UINT Label;
    UINT Invitation;
    const PROPERTY_BEHAVIOR *Behavior;
} PROPERTY_INFO;

static const PROPERTY_BEHAVIOR GroupBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_GENERAL, PDAT_DEFAULT, PDCOT_NONE, COP_EQUAL
};

static const PROPERTY_BEHAVIOR NameBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_ALPHANUMERIC, PDRDT_GENERAL,
    PDSD_A_Z, PDAT_DEFAULT, PDCOT_STRING, COP_WORD_EQUAL
};

static const PROPERTY_BEHAVIOR TextBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_A_Z, PDAT_DEFAULT, PDCOT_STRING, COP_WORD_EQUAL
};

static const PROPERTY_BEHAVIOR TypeBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_A_Z, PDAT_UNION, PDCOT_STRING, COP_EQUAL
};

static const PROPERTY_BEHAVIOR TagsBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_A_Z, PDAT_UNION, PDCOT_STRING, COP_WORD_EQUAL
};

static const PROPERTY_BEHAVIOR AttributesBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_A_Z, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR VersionBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_LOWEST_HIGHEST, PDAT_DEFAULT, PDCOT_STRING, COP_WORD_EQUAL
};

static const PROPERTY_BEHAVIOR NumberBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR CountBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_DYNAMIC, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_SUM, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR SizeBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_SIZE, PDRDT_SIZE,
    PDSD_SMALLEST_BIGGEST, PDAT_SUM, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR CapacityBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_SIZE, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR DateBehavior =
{
    PDDT_DATETIME, SHCOLSTATE_TYPE_DATE, PDGR_DATE, PDRDT_DATE,
    PDSD_OLDEST_NEWEST, PDAT_DATERANGE, PDCOT_DATETIME, COP_EQUAL
};

static const PROPERTY_BEHAVIOR KindBehavior =
{
    PDDT_ENUMERATED, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_A_Z, PDAT_UNION, PDCOT_STRING, COP_EQUAL
};

static const PROPERTY_BEHAVIOR PerceivedTypeBehavior =
{
    PDDT_ENUMERATED, SHCOLSTATE_TYPE_STR, PDGR_ALPHANUMERIC, PDRDT_GENERAL,
    PDSD_A_Z, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR RatingBehavior =
{
    PDDT_ENUMERATED, SHCOLSTATE_TYPE_STR, PDGR_ENUMERATED, PDRDT_GENERAL,
    PDSD_LOWEST_HIGHEST, PDAT_AVERAGE, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR CopyrightBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_OLDEST_NEWEST, PDAT_DEFAULT, PDCOT_STRING, COP_WORD_EQUAL
};

static const PROPERTY_BEHAVIOR QuantityBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_DYNAMIC, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR RevisionBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_REVISION,
    PDSD_A_Z, PDAT_DEFAULT, PDCOT_STRING, COP_WORD_EQUAL
};

static const PROPERTY_BEHAVIOR DimensionsBehavior =
{
    PDDT_STRING, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_STRING, COP_WORD_EQUAL
};

static const PROPERTY_BEHAVIOR TrackBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_LOWEST_HIGHEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR DurationBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_ENUMERATED, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_SUM, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR YearBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_DYNAMIC, PDRDT_GENERAL,
    PDSD_OLDEST_NEWEST, PDAT_UNION, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR FrameSizeBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_DISCRETE, PDRDT_SIZE,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR FrameRateBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_DYNAMIC, PDRDT_RATE,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR ChannelsBehavior =
{
    PDDT_ENUMERATED, SHCOLSTATE_TYPE_STR, PDGR_DYNAMIC, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR StatusBehavior =
{
    PDDT_ENUMERATED, SHCOLSTATE_TYPE_STR, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR ProtectionBehavior =
{
    PDDT_ENUMERATED, SHCOLSTATE_TYPE_STR, PDGR_ENUMERATED, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR BooleanBehavior =
{
    PDDT_BOOLEAN, SHCOLSTATE_TYPE_INT, PDGR_DISCRETE, PDRDT_GENERAL,
    PDSD_A_Z, PDAT_DEFAULT, PDCOT_BOOLEAN, COP_EQUAL
};

static const PROPERTY_BEHAVIOR BitRateBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_ENUMERATED, PDRDT_GENERAL,
    PDSD_LOWEST_HIGHEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

static const PROPERTY_BEHAVIOR PercentBehavior =
{
    PDDT_NUMBER, SHCOLSTATE_TYPE_INT, PDGR_PERCENT, PDRDT_GENERAL,
    PDSD_SMALLEST_BIGGEST, PDAT_DEFAULT, PDCOT_NUMBER, COP_EQUAL
};

#define GROUPABLE (PDTF_CANGROUPBY | PDTF_CANSTACKBY)
#define INNATE (GROUPABLE | PDTF_ISINNATE)
#define VISIBLE_INNATE (INNATE | PDTF_ISVIEWABLE)
#define INDEXED (VISIBLE_INNATE | PDTF_SEARCHRAWVALUE)
#define PURGEABLE (GROUPABLE | PDTF_CANBEPURGED)
#define EDITABLE (PURGEABLE | PDTF_ISVIEWABLE)

static const PROPERTY_INFO Properties[] =
{
    { &PKEY_Null, L"System.Null", NULL, VT_NULL,
      INNATE, 0, 20, 0, 0, &GroupBehavior },
    { &PKEY_ItemName, L"System.ItemName", NULL, VT_LPWSTR,
      INNATE, 0, 20, 0, 0, &NameBehavior },
    { &PKEY_ItemNameDisplay, L"System.ItemNameDisplay", L"Name", VT_LPWSTR,
      INDEXED, 0, 20, IDS_ITEMNAMEDISPLAY, IDS_EDIT_ITEMNAMEDISPLAY, &NameBehavior },
    { &PKEY_ItemNameDisplayWithoutExtension, L"System.ItemNameDisplayWithoutExtension", NULL, VT_LPWSTR,
      INNATE, 0, 20, 0, 0, &NameBehavior },
    { &PKEY_ItemPathDisplay, L"System.ItemPathDisplay", NULL, VT_LPWSTR,
      VISIBLE_INNATE, 0, 20, IDS_ITEMPATHDISPLAY, IDS_EDIT_ITEMPATHDISPLAY, &TextBehavior },
    { &PKEY_ItemPathDisplayNarrow, L"System.ItemPathDisplayNarrow", NULL, VT_LPWSTR,
      INNATE, 0, 60, IDS_ITEMPATHDISPLAY, 0, &TextBehavior },
    { &PKEY_ItemFolderNameDisplay, L"System.ItemFolderNameDisplay", L"Directory", VT_LPWSTR,
      VISIBLE_INNATE, 0, 20, IDS_ITEMFOLDERNAMEDISPLAY, IDS_EDIT_ITEMFOLDERNAMEDISPLAY, &TextBehavior },
    { &PKEY_ItemFolderPathDisplay, L"System.ItemFolderPathDisplay", NULL, VT_LPWSTR,
      VISIBLE_INNATE, 0, 15, IDS_ITEMFOLDERPATHDISPLAY, IDS_EDIT_ITEMFOLDERPATHDISPLAY, &TextBehavior },
    { &PKEY_ItemFolderPathDisplayNarrow, L"System.ItemFolderPathDisplayNarrow", NULL, VT_LPWSTR,
      VISIBLE_INNATE, 0, 15, IDS_ITEMFOLDERPATHDISPLAYNARROW, IDS_EDIT_ITEMFOLDERPATHDISPLAYNARROW, &TextBehavior },
    { &PKEY_FolderNameDisplay, L"System.FolderNameDisplay", NULL, VT_LPWSTR,
      INNATE, 0, 20, 0, 0, &NameBehavior },
    { &PKEY_ItemType, L"System.ItemType", NULL, VT_LPWSTR,
      INDEXED, 0, 15, IDS_ITEMTYPE, IDS_EDIT_ITEMTYPE, &TypeBehavior },
    { &PKEY_ItemTypeText, L"System.ItemTypeText", L"Type", VT_LPWSTR,
      INDEXED, 0, 15, IDS_ITEMTYPETEXT, IDS_EDIT_ITEMTYPE, &TagsBehavior },
    { &PKEY_FileName, L"System.FileName", NULL, VT_LPWSTR,
      INDEXED, 0, 24, IDS_FILENAME, IDS_EDIT_FILENAME, &NameBehavior },
    { &PKEY_FileExtension, L"System.FileExtension", NULL, VT_LPWSTR,
      VISIBLE_INNATE, 0, 20, IDS_FILEEXTENSION, IDS_EDIT_FILEEXTENSION, &TextBehavior },
    { &PKEY_FileAttributes, L"System.FileAttributes", L"Attributes", VT_UI4,
      VISIBLE_INNATE, 0, 8, IDS_FILEATTRIBUTES, 0, &AttributesBehavior },
    { &PKEY_FileOwner, L"System.FileOwner", NULL, VT_LPWSTR,
      VISIBLE_INNATE, 0, 20, IDS_FILEOWNER, 0, &TextBehavior },
    { &PKEY_FileDescription, L"System.FileDescription", NULL, VT_LPWSTR,
      VISIBLE_INNATE, 0, 30, IDS_FILEDESCRIPTION, 0, &TextBehavior },
    { &PKEY_FileVersion, L"System.FileVersion", NULL, VT_LPWSTR,
      VISIBLE_INNATE, 0, 20, IDS_FILEVERSION, 0, &VersionBehavior },
    { &PKEY_FileFRN, L"System.FileFRN", NULL, VT_UI8,
      INNATE, 0, 20, 0, 0, &NumberBehavior },
    { &PKEY_FileCount, L"System.FileCount", NULL, VT_UI8,
      VISIBLE_INNATE, 0, 20, IDS_FILECOUNT, 0, &CountBehavior },
    { &PKEY_Size, L"System.Size", L"Size", VT_UI8,
      VISIBLE_INNATE, PDVF_RIGHTALIGN | PDVF_SORTDESCENDING, 10, IDS_SIZE, IDS_EDIT_SIZE, &SizeBehavior },
    { &PKEY_TotalFileSize, L"System.TotalFileSize", NULL, VT_UI8,
      VISIBLE_INNATE, 0, 12, IDS_TOTALFILESIZE, 0, &CapacityBehavior },
    { &PKEY_DateModified, L"System.DateModified", L"Write", VT_FILETIME,
      VISIBLE_INNATE, PDVF_SORTDESCENDING, 18, IDS_DATEMODIFIED, IDS_EDIT_DATEMODIFIED, &DateBehavior },
    { &PKEY_DateAccessed, L"System.DateAccessed", L"Access", VT_FILETIME,
      VISIBLE_INNATE, PDVF_SORTDESCENDING, 20, IDS_DATEACCESSED, IDS_EDIT_DATEACCESSED, &DateBehavior },
    { &PKEY_DateCreated, L"System.DateCreated", L"Create", VT_FILETIME,
      VISIBLE_INNATE, PDVF_SORTDESCENDING, 20, IDS_DATECREATED, IDS_EDIT_DATECREATED, &DateBehavior },
    { &PKEY_ItemDate, L"System.ItemDate", NULL, VT_FILETIME,
      VISIBLE_INNATE, PDVF_SORTDESCENDING, 20, IDS_ITEMDATE, IDS_EDIT_ITEMDATE, &DateBehavior },
    { &PKEY_ComputerName, L"System.ComputerName", NULL, VT_LPWSTR,
      VISIBLE_INNATE, 0, 23, IDS_COMPUTERNAME, 0, &TextBehavior },
    { &PKEY_Kind, L"System.Kind", NULL, VT_VECTOR | VT_LPWSTR,
      VISIBLE_INNATE | PDTF_MULTIPLEVALUES, 0, 20, IDS_KIND, IDS_EDIT_KIND, &KindBehavior },
    { &PKEY_KindText, L"System.KindText", NULL, VT_LPWSTR,
      INNATE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PerceivedType, L"System.PerceivedType", NULL, VT_I4,
      VISIBLE_INNATE, 0, 20, IDS_PERCEIVEDTYPE, 0, &PerceivedTypeBehavior },
    { &PKEY_MIMEType, L"System.MIMEType", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_ParsingPath, L"System.ParsingPath", NULL, VT_LPWSTR,
      INNATE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_ParsingName, L"System.ParsingName", NULL, VT_LPWSTR,
      INNATE | PDTF_SEARCHRAWVALUE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_Link_TargetParsingPath, L"System.Link.TargetParsingPath", L"LinkTarget", VT_LPWSTR,
      VISIBLE_INNATE, 0, 20, IDS_LINK_TARGETPARSINGPATH, 0, &TextBehavior },
    { &PKEY_Search_Rank, L"System.Search.Rank", L"Rank", VT_I4,
      VISIBLE_INNATE, PDVF_SORTDESCENDING, 20, IDS_SEARCH_RANK, 0, &NumberBehavior },
    { &PKEY_Title, L"System.Title", L"DocTitle", VT_LPWSTR,
      EDITABLE, 0, 20, IDS_TITLE, IDS_EDIT_TITLE, &NameBehavior },
    { &PKEY_Subject, L"System.Subject", L"DocSubject", VT_LPWSTR,
      EDITABLE, 0, 30, IDS_SUBJECT, IDS_EDIT_SUBJECT, &NameBehavior },
    { &PKEY_Author, L"System.Author", L"DocAuthor", VT_VECTOR | VT_LPWSTR,
      EDITABLE | PDTF_MULTIPLEVALUES, 0, 9, IDS_AUTHOR, IDS_EDIT_AUTHOR, &TagsBehavior },
    { &PKEY_Keywords, L"System.Keywords", L"DocKeywords", VT_VECTOR | VT_LPWSTR,
      EDITABLE | PDTF_ISTREEPROPERTY | PDTF_MULTIPLEVALUES | PDTF_SEARCHRAWVALUE, 0, 11, IDS_KEYWORDS, IDS_EDIT_KEYWORDS, &TagsBehavior },
    { &PKEY_Comment, L"System.Comment", L"DocComments", VT_LPWSTR,
      EDITABLE, PDVF_HIDELABEL, 23, IDS_COMMENT, IDS_EDIT_COMMENT, &TextBehavior },
    { &PKEY_Rating, L"System.Rating", NULL, VT_UI4,
      EDITABLE, 0, 12, IDS_RATING, 0, &RatingBehavior },
    { &PKEY_RatingText, L"System.RatingText", NULL, VT_LPWSTR,
      INNATE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_Category, L"System.Category", L"DocCategory", VT_VECTOR | VT_LPWSTR,
      EDITABLE | PDTF_MULTIPLEVALUES, 0, 20, IDS_CATEGORY, IDS_EDIT_CATEGORY, &TagsBehavior },
    { &PKEY_Company, L"System.Company", L"DocCompany", VT_LPWSTR,
      EDITABLE, 0, 23, IDS_COMPANY, IDS_EDIT_COMPANY, &TextBehavior },
    { &PKEY_Copyright, L"System.Copyright", NULL, VT_LPWSTR,
      EDITABLE, 0, 23, IDS_COPYRIGHT, 0, &CopyrightBehavior },
    { &PKEY_ApplicationName, L"System.ApplicationName", L"DocAppName", VT_LPWSTR,
      EDITABLE | PDTF_ISINNATE, 0, 20, IDS_APPLICATIONNAME, IDS_EDIT_APPLICATIONNAME, &TextBehavior },
    { &PKEY_Document_LastAuthor, L"System.Document.LastAuthor", L"DocLastAuthor", VT_LPWSTR,
      PURGEABLE | PDTF_ISINNATE, 0, 20, IDS_DOCUMENT_LASTAUTHOR, 0, &TextBehavior },
    { &PKEY_Document_Manager, L"System.Document.Manager", L"DocManager", VT_LPWSTR,
      PURGEABLE, 0, 20, IDS_DOCUMENT_MANAGER, IDS_EDIT_DOCUMENT_MANAGER, &TextBehavior },
    { &PKEY_Document_Template, L"System.Document.Template", L"DocTemplate", VT_LPWSTR,
      INNATE, 0, 20, IDS_DOCUMENT_TEMPLATE, 0, &TextBehavior },
    { &PKEY_Document_PageCount, L"System.Document.PageCount", L"DocPageCount", VT_I4,
      VISIBLE_INNATE, 0, 10, IDS_DOCUMENT_PAGECOUNT, 0, &NumberBehavior },
    { &PKEY_Document_WordCount, L"System.Document.WordCount", L"DocWordCount", VT_I4,
      VISIBLE_INNATE, 0, 20, IDS_DOCUMENT_WORDCOUNT, 0, &QuantityBehavior },
    { &PKEY_Document_DateCreated, L"System.Document.DateCreated", L"DocCreatedTm", VT_FILETIME,
      VISIBLE_INNATE, PDVF_SORTDESCENDING, 20, IDS_DOCUMENT_DATECREATED, 0, &DateBehavior },
    { &PKEY_Document_DateSaved, L"System.Document.DateSaved", L"DocLastSavedTm", VT_FILETIME,
      VISIBLE_INNATE, PDVF_SORTDESCENDING, 20, IDS_DOCUMENT_DATESAVED, IDS_EDIT_DOCUMENT_DATESAVED, &DateBehavior },
    { &PKEY_Document_RevisionNumber, L"System.Document.RevisionNumber", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, IDS_DOCUMENT_REVISIONNUMBER, IDS_EDIT_DOCUMENT_REVISIONNUMBER, &RevisionBehavior },
    { &PKEY_Document_ByteCount, L"System.Document.ByteCount", NULL, VT_I4,
      INNATE, 0, 20, IDS_DOCUMENT_BYTECOUNT, 0, &QuantityBehavior },
    { &PKEY_Document_CharacterCount, L"System.Document.CharacterCount", NULL, VT_I4,
      INNATE, 0, 20, IDS_DOCUMENT_CHARACTERCOUNT, 0, &QuantityBehavior },
    { &PKEY_Document_LineCount, L"System.Document.LineCount", NULL, VT_I4,
      INNATE, 0, 20, IDS_DOCUMENT_LINECOUNT, 0, &QuantityBehavior },
    { &PKEY_Document_ParagraphCount, L"System.Document.ParagraphCount", NULL, VT_I4,
      INNATE, 0, 20, IDS_DOCUMENT_PARAGRAPHCOUNT, 0, &QuantityBehavior },
    { &PKEY_Document_SlideCount, L"System.Document.SlideCount", NULL, VT_I4,
      VISIBLE_INNATE, 0, 20, IDS_DOCUMENT_SLIDECOUNT, 0, &QuantityBehavior },
    { &PKEY_Document_NoteCount, L"System.Document.NoteCount", NULL, VT_I4,
      INNATE, 0, 20, IDS_DOCUMENT_NOTECOUNT, 0, &QuantityBehavior },
    { &PKEY_Document_TotalEditingTime, L"System.Document.TotalEditingTime", NULL, VT_UI8,
      VISIBLE_INNATE, 0, 15, IDS_DOCUMENT_TOTALEDITINGTIME, 0, &CountBehavior },
    { &PKEY_Image_Dimensions, L"System.Image.Dimensions", L"Dimensions", VT_LPWSTR,
      VISIBLE_INNATE, 0, 20, IDS_IMAGE_DIMENSIONS, IDS_EDIT_IMAGE_DIMENSIONS, &DimensionsBehavior },
    { &PKEY_Image_HorizontalSize, L"System.Image.HorizontalSize", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_IMAGE_HORIZONTALSIZE, 0, &NumberBehavior },
    { &PKEY_Image_VerticalSize, L"System.Image.VerticalSize", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_IMAGE_VERTICALSIZE, 0, &NumberBehavior },
    { &PKEY_Image_BitDepth, L"System.Image.BitDepth", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_IMAGE_BITDEPTH, 0, &QuantityBehavior },
    { &PKEY_Image_HorizontalResolution, L"System.Image.HorizontalResolution", NULL, VT_R8,
      VISIBLE_INNATE, 0, 20, IDS_IMAGE_HORIZONTALRESOLUTION, 0, &QuantityBehavior },
    { &PKEY_Image_VerticalResolution, L"System.Image.VerticalResolution", NULL, VT_R8,
      VISIBLE_INNATE, 0, 20, IDS_IMAGE_VERTICALRESOLUTION, 0, &QuantityBehavior },
    { &PKEY_Photo_DateTaken, L"System.Photo.DateTaken", L"WhenTaken", VT_FILETIME,
      EDITABLE, PDVF_SORTDESCENDING, 15, IDS_PHOTO_DATETAKEN, IDS_EDIT_PHOTO_DATETAKEN, &DateBehavior },
    { &PKEY_Photo_CameraModel, L"System.Photo.CameraModel", L"CameraModel", VT_LPWSTR,
      EDITABLE, 0, 20, IDS_PHOTO_CAMERAMODEL, IDS_EDIT_PHOTO_CAMERAMODEL, &TextBehavior },
    { &PKEY_Photo_CameraManufacturer, L"System.Photo.CameraManufacturer", NULL, VT_LPWSTR,
      EDITABLE, 0, 20, IDS_PHOTO_CAMERAMANUFACTURER, 0, &TextBehavior },
    { &PKEY_Music_Artist, L"System.Music.Artist", L"Artist", VT_VECTOR | VT_LPWSTR,
      EDITABLE | PDTF_MULTIPLEVALUES, 0, 15, IDS_MUSIC_ARTIST, IDS_EDIT_MUSIC_ARTIST, &TagsBehavior },
    { &PKEY_Music_AlbumArtist, L"System.Music.AlbumArtist", NULL, VT_LPWSTR,
      EDITABLE, 0, 15, IDS_MUSIC_ALBUMARTIST, IDS_EDIT_MUSIC_ALBUMARTIST, &TextBehavior },
    { &PKEY_Music_AlbumTitle, L"System.Music.AlbumTitle", L"Album", VT_LPWSTR,
      EDITABLE, 0, 17, IDS_MUSIC_ALBUMTITLE, IDS_EDIT_MUSIC_ALBUMTITLE, &TagsBehavior },
    { &PKEY_Music_Genre, L"System.Music.Genre", NULL, VT_VECTOR | VT_LPWSTR,
      EDITABLE | PDTF_MULTIPLEVALUES, 0, 13, IDS_MUSIC_GENRE, IDS_EDIT_MUSIC_GENRE, &TagsBehavior },
    { &PKEY_Music_TrackNumber, L"System.Music.TrackNumber", L"Track", VT_UI4,
      EDITABLE, 0, 5, IDS_MUSIC_TRACKNUMBER, IDS_EDIT_MUSIC_TRACKNUMBER, &TrackBehavior },
    { &PKEY_Media_Duration, L"System.Media.Duration", L"Duration", VT_UI8,
      VISIBLE_INNATE, 0, 15, IDS_MEDIA_DURATION, 0, &DurationBehavior },
    { &PKEY_Media_Year, L"System.Media.Year", L"Year", VT_UI4,
      EDITABLE, 0, 10, IDS_MEDIA_YEAR, IDS_EDIT_MEDIA_YEAR, &YearBehavior },
    { &PKEY_Video_FrameWidth, L"System.Video.FrameWidth", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_VIDEO_FRAMEWIDTH, 0, &FrameSizeBehavior },
    { &PKEY_Video_FrameHeight, L"System.Video.FrameHeight", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_VIDEO_FRAMEHEIGHT, 0, &FrameSizeBehavior },
    { &PKEY_Video_FrameRate, L"System.Video.FrameRate", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_VIDEO_FRAMERATE, 0, &FrameRateBehavior },
    { &PKEY_Video_EncodingBitrate, L"System.Video.EncodingBitrate", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_VIDEO_ENCODINGBITRATE, 0, &QuantityBehavior },
    { &PKEY_Audio_ChannelCount, L"System.Audio.ChannelCount", NULL, VT_UI4,
      INNATE, 0, 20, IDS_AUDIO_CHANNELCOUNT, 0, &ChannelsBehavior },
    { &PKEY_Audio_Compression, L"System.Audio.Compression", NULL, VT_LPWSTR,
      INNATE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_Audio_Format, L"System.Audio.Format", NULL, VT_LPWSTR,
      INNATE, 0, 20, IDS_AUDIO_FORMAT, IDS_EDIT_AUDIO_FORMAT, &TextBehavior },
    { &PKEY_Audio_IsVariableBitRate, L"System.Audio.IsVariableBitRate", NULL, VT_BOOL,
      INNATE, 0, 20, 0, 0, &BooleanBehavior },
    { &PKEY_Audio_PeakValue, L"System.Audio.PeakValue", NULL, VT_UI4,
      INNATE, 0, 20, 0, 0, &NumberBehavior },
    { &PKEY_Audio_SampleRate, L"System.Audio.SampleRate", NULL, VT_UI4,
      INNATE, 0, 20, IDS_AUDIO_SAMPLERATE, 0, &QuantityBehavior },
    { &PKEY_Audio_SampleSize, L"System.Audio.SampleSize", NULL, VT_UI4,
      INNATE, 0, 20, IDS_AUDIO_SAMPLESIZE, 0, &QuantityBehavior },
    { &PKEY_Audio_StreamName, L"System.Audio.StreamName", NULL, VT_LPWSTR,
      INNATE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_Audio_StreamNumber, L"System.Audio.StreamNumber", NULL, VT_UI2,
      INNATE, 0, 20, 0, 0, &NumberBehavior },
    { &PKEY_Audio_EncodingBitrate, L"System.Audio.EncodingBitrate", L"Bitrate", VT_UI4,
      VISIBLE_INNATE, 0, 15, IDS_AUDIO_ENCODINGBITRATE, 0, &BitRateBehavior },
    { &PKEY_Capacity, L"System.Capacity", NULL, VT_UI8,
      VISIBLE_INNATE, 0, 20, IDS_CAPACITY, 0, &CapacityBehavior },
    { &PKEY_FreeSpace, L"System.FreeSpace", NULL, VT_UI8,
      VISIBLE_INNATE, 0, 20, IDS_FREESPACE, 0, &CapacityBehavior },
    { &PKEY_PercentFull, L"System.PercentFull", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_PERCENTFULL, 0, &PercentBehavior },
    { &PKEY_Volume_FileSystem, L"System.Volume.FileSystem", NULL, VT_LPWSTR,
      INNATE, 0, 20, IDS_VOLUME_FILESYSTEM, 0, &TextBehavior },
    { &PKEY_Volume_IsMappedDrive, L"System.Volume.IsMappedDrive", NULL, VT_BOOL,
      INNATE, 0, 20, 0, 0, &BooleanBehavior },
    { &PKEY_DRM_IsProtected, L"System.DRM.IsProtected", L"Protected", VT_BOOL,
      VISIBLE_INNATE, 0, 10, IDS_DRM_ISPROTECTED, 0, &BooleanBehavior },
    { &PKEY_StorageProviderState, L"System.StorageProviderState", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_STORAGEPROVIDERSTATE, 0, &StatusBehavior },
    { &PKEY_OfflineAvailability, L"System.OfflineAvailability", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_OFFLINEAVAILABILITY, 0, &StatusBehavior },
    { &PKEY_OfflineStatus, L"System.OfflineStatus", NULL, VT_UI4,
      VISIBLE_INNATE, 0, 20, IDS_OFFLINESTATUS, 0, &StatusBehavior },
    { &PKEY_SharedWith, L"System.SharedWith", NULL, VT_VECTOR | VT_LPWSTR,
      VISIBLE_INNATE | PDTF_MULTIPLEVALUES, 0, 20, IDS_SHAREDWITH, 0, &TagsBehavior },
    { &PKEY_Volume_BitLockerProtection, L"System.Volume.BitLockerProtection", NULL, VT_I4,
      INNATE, 0, 20, IDS_VOLUME_BITLOCKERPROTECTION, 0, &ProtectionBehavior },
    { &PKEY_Computer_DecoratedFreeSpace, L"System.Computer.DecoratedFreeSpace", NULL, VT_VECTOR | VT_UI8,
      INNATE | PDTF_MULTIPLEVALUES, 0, 20, IDS_COMPUTER_DECORATEDFREESPACE, 0, &NumberBehavior },
    { &PKEY_LayoutPattern_PlaceHolder, L"System.LayoutPattern.PlaceHolder", NULL, VT_NULL,
      INNATE, 0, 20, 0, 0, &GroupBehavior },
    { &PKEY_PropList_SetDefaultsFor, L"System.PropList.SetDefaultsFor", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_PreviewTitle, L"System.PropList.PreviewTitle", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_PreviewDetails, L"System.PropList.PreviewDetails", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_FullDetails, L"System.PropList.FullDetails", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_InfoTip, L"System.PropList.InfoTip", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_TileInfo, L"System.PropList.TileInfo", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_QuickTip, L"System.PropList.QuickTip", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_ExtendedTileInfo, L"System.PropList.ExtendedTileInfo", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_FileOperationPrompt, L"System.PropList.FileOperationPrompt", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_NonPersonal, L"System.PropList.NonPersonal", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_ContentViewModeForBrowse, L"System.PropList.ContentViewModeForBrowse", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_PropList_ContentViewModeForSearch, L"System.PropList.ContentViewModeForSearch", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, 0, 0, &TextBehavior },
    { &PKEY_AppUserModel_ExcludeFromShowInNewInstall, L"System.AppUserModel.ExcludeFromShowInNewInstall", NULL, VT_BOOL,
      PURGEABLE, 0, 20, IDS_APPUSERMODEL_EXCLUDEFROMSHOWINNEWINSTALL, 0, &BooleanBehavior },
    { &PKEY_AppUserModel_ID, L"System.AppUserModel.ID", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, IDS_APPUSERMODEL_ID, 0, &VersionBehavior },
    { &PKEY_AppUserModel_IsDestListSeparator, L"System.AppUserModel.IsDestListSeparator", NULL, VT_BOOL,
      PURGEABLE, 0, 20, IDS_APPUSERMODEL_ISDESTLISTSEPARATOR, 0, &BooleanBehavior },
    { &PKEY_AppUserModel_PreventPinning, L"System.AppUserModel.PreventPinning", NULL, VT_BOOL,
      PURGEABLE, 0, 20, IDS_APPUSERMODEL_PREVENTPINNING, 0, &BooleanBehavior },
    { &PKEY_AppUserModel_RelaunchCommand, L"System.AppUserModel.RelaunchCommand", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, IDS_APPUSERMODEL_RELAUNCHCOMMAND, 0, &TextBehavior },
    { &PKEY_AppUserModel_RelaunchDisplayNameResource, L"System.AppUserModel.RelaunchDisplayNameResource", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, IDS_APPUSERMODEL_RELAUNCHDISPLAYNAMERESOURCE, 0, &TextBehavior },
    { &PKEY_AppUserModel_RelaunchIconResource, L"System.AppUserModel.RelaunchIconResource", NULL, VT_LPWSTR,
      PURGEABLE, 0, 20, IDS_APPUSERMODEL_RELAUNCHICONRESOURCE, 0, &TextBehavior },
    { &PKEY_PropGroup_Description, L"System.PropGroup.Description", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_DESCRIPTION, 0, &GroupBehavior },
    { &PKEY_PropGroup_FileSystem, L"System.PropGroup.FileSystem", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_FILESYSTEM, 0, &GroupBehavior },
    { &PKEY_PropGroup_Origin, L"System.PropGroup.Origin", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_ORIGIN, 0, &GroupBehavior },
    { &PKEY_PropGroup_Image, L"System.PropGroup.Image", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_IMAGE, 0, &GroupBehavior },
    { &PKEY_PropGroup_PhotoAdvanced, L"System.PropGroup.PhotoAdvanced", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_PHOTOADVANCED, 0, &GroupBehavior },
    { &PKEY_PropGroup_Media, L"System.PropGroup.Media", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_MEDIA, 0, &GroupBehavior },
    { &PKEY_PropGroup_Audio, L"System.PropGroup.Audio", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_AUDIO, 0, &GroupBehavior },
    { &PKEY_PropGroup_Video, L"System.PropGroup.Video", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_VIDEO, 0, &GroupBehavior },
    { &PKEY_PropGroup_General, L"System.PropGroup.General", NULL, VT_NULL,
      PURGEABLE | PDTF_ISGROUP, 0, 20, IDS_PROPGROUP_GENERAL, 0, &GroupBehavior }
};

#undef EDITABLE
#undef PURGEABLE
#undef INDEXED
#undef VISIBLE_INNATE
#undef INNATE
#undef GROUPABLE

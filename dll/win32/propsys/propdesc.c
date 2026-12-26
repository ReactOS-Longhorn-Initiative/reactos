/*
 * PROJECT:     ReactOS Property System
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Shell property lookup and descriptions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#ifdef __REACTOS__

#include <winuser.h>
#include <winreg.h>
#include <propvarutil.h>
#include "schema.h"

extern IMAGE_DOS_HEADER __ImageBase;

typedef struct
{
    IPropertyDescription2 Interface;
    LONG References;
    PROPERTY_INFO Info;
    PROPERTYKEY LiteralKey;
} PROPERTY_DESCRIPTION;

static
PROPERTY_DESCRIPTION *
DescriptionFromInterface(
    _In_ IPropertyDescription2 *Interface)
{
    return CONTAINING_RECORD(Interface, PROPERTY_DESCRIPTION, Interface);
}

static
HRESULT
CopyString(
    _In_reads_(Length) PCWSTR Text,
    _In_ SIZE_T Length,
    _Outptr_ PWSTR *Result)
{
    if (Length >= SIZE_MAX / sizeof(WCHAR))
        return E_OUTOFMEMORY;

    *Result = CoTaskMemAlloc((Length + 1) * sizeof(WCHAR));
    if (!*Result)
        return E_OUTOFMEMORY;

    CopyMemory(*Result, Text, Length * sizeof(WCHAR));
    (*Result)[Length] = UNICODE_NULL;
    return S_OK;
}

static
HRESULT
LoadPropertyString(
    _In_ UINT Id,
    _Outptr_ PWSTR *Result)
{
    PCWSTR Text;
    int Length;

    if (!Result)
        return E_POINTER;

    *Result = NULL;
    if (!Id)
        return E_FAIL;

    Length = LoadStringW((HINSTANCE)&__ImageBase, Id, (PWSTR)&Text, 0);
    if (!Length)
        return E_FAIL;
    return CopyString(Text, Length, Result);
}

static
const PROPERTY_INFO *
FindPropertyByName(
    _In_ PCWSTR Name)
{
    UINT Index;

    for (Index = 0; Index < ARRAYSIZE(Properties); Index++)
    {
        const PROPERTY_INFO *Info = &Properties[Index];

        if (!wcscmp(Info->Name, Name) || (Info->Alias && !_wcsicmp(Info->Alias, Name)))
            return Info;
    }
    return NULL;
}

static
const PROPERTY_INFO *
FindPropertyByKey(
    _In_ REFPROPERTYKEY Key)
{
    UINT Index;

    for (Index = 0; Index < ARRAYSIZE(Properties); Index++)
    {
        if (IsEqualPropertyKey(*Key, *Properties[Index].Key))
            return &Properties[Index];
    }
    return NULL;
}

HRESULT
WINAPI
PSGetPropertyKeyFromName(
    _In_ PCWSTR Name,
    _Out_ PROPERTYKEY *Key)
{
    const PROPERTY_INFO *Info;

    if (!Key)
        return E_POINTER;
    ZeroMemory(Key, sizeof(*Key));
    if (!Name)
        return E_INVALIDARG;

    if (*Name == L'{')
        return PSPropertyKeyFromString(Name, Key);

    Info = FindPropertyByName(Name);
    if (!Info)
        return TYPE_E_ELEMENTNOTFOUND;
    *Key = *Info->Key;
    return S_OK;
}

HRESULT
WINAPI
PSGetNameFromPropertyKey(
    _In_ REFPROPERTYKEY Key,
    _Outptr_ PWSTR *Name)
{
    const PROPERTY_INFO *Info;

    if (!Name)
        return E_POINTER;
    *Name = NULL;
    if (!Key)
        return E_INVALIDARG;

    Info = FindPropertyByKey(Key);
    if (!Info)
        return TYPE_E_ELEMENTNOTFOUND;
    return CopyString(Info->Name, wcslen(Info->Name), Name);
}

static
HRESULT
STDMETHODCALLTYPE
Description_QueryInterface(
    _In_ IPropertyDescription2 *Interface,
    _In_ REFIID Id,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!IsEqualIID(Id, &IID_IUnknown) && !IsEqualIID(Id, &IID_IPropertyDescription) &&
        !IsEqualIID(Id, &IID_IPropertyDescription2))
    {
        return E_NOINTERFACE;
    }

    IPropertyDescription2_AddRef(Interface);
    *Result = Interface;
    return S_OK;
}

static
ULONG
STDMETHODCALLTYPE
Description_AddRef(
    _In_ IPropertyDescription2 *Interface)
{
    return InterlockedIncrement(&DescriptionFromInterface(Interface)->References);
}

static
ULONG
STDMETHODCALLTYPE
Description_Release(
    _In_ IPropertyDescription2 *Interface)
{
    PROPERTY_DESCRIPTION *Description = DescriptionFromInterface(Interface);
    ULONG References = InterlockedDecrement(&Description->References);

    if (!References)
        CoTaskMemFree(Description);
    return References;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetCanonicalName(
    _In_ IPropertyDescription2 *Interface,
    _Outptr_ PWSTR *Result)
{
    PCWSTR Name = DescriptionFromInterface(Interface)->Info.Name;

    if (!Result)
        return E_POINTER;
    return CopyString(Name, wcslen(Name), Result);
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetDisplayName(
    _In_ IPropertyDescription2 *Interface,
    _Outptr_ PWSTR *Result)
{
    return LoadPropertyString(DescriptionFromInterface(Interface)->Info.Label, Result);
}

static
HRESULT
GetInvitation(
    _In_ const PROPERTY_INFO *Info,
    _Outptr_ PWSTR *Result)
{
    HRESULT hr;

    if (Info->Invitation)
        return LoadPropertyString(Info->Invitation, Result);

    hr = LoadPropertyString(IDS_EDIT_DEFAULT, Result);
    return FAILED(hr) ? hr : S_FALSE;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetEditInvitation(
    _In_ IPropertyDescription2 *Interface,
    _Outptr_ PWSTR *Result)
{
    return GetInvitation(&DescriptionFromInterface(Interface)->Info, Result);
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetTypeFlags(
    _In_ IPropertyDescription2 *Interface,
    _In_ PROPDESC_TYPE_FLAGS Mask,
    _Out_ PROPDESC_TYPE_FLAGS *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Flags & Mask;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetPropertyKey(
    _In_ IPropertyDescription2 *Interface,
    _Out_ PROPERTYKEY *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = *DescriptionFromInterface(Interface)->Info.Key;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetPropertyType(
    _In_ IPropertyDescription2 *Interface,
    _Out_ VARTYPE *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Type;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetViewFlags(
    _In_ IPropertyDescription2 *Interface,
    _Out_ PROPDESC_VIEW_FLAGS *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.View;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetDefaultColumnWidth(
    _In_ IPropertyDescription2 *Interface,
    _Out_ UINT *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Width;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetDisplayType(
    _In_ IPropertyDescription2 *Interface,
    _Out_ PROPDESC_DISPLAYTYPE *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Behavior->Display;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetColumnState(
    _In_ IPropertyDescription2 *Interface,
    _Out_ SHCOLSTATEF *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Behavior->Column;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetGroupingRange(
    _In_ IPropertyDescription2 *Interface,
    _Out_ PROPDESC_GROUPING_RANGE *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Behavior->Grouping;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetRelativeDescriptionType(
    _In_ IPropertyDescription2 *Interface,
    _Out_ PROPDESC_RELATIVEDESCRIPTION_TYPE *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Behavior->Relative;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetSortDescription(
    _In_ IPropertyDescription2 *Interface,
    _Out_ PROPDESC_SORTDESCRIPTION *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Behavior->Sort;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetAggregationType(
    _In_ IPropertyDescription2 *Interface,
    _Out_ PROPDESC_AGGREGATION_TYPE *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = DescriptionFromInterface(Interface)->Info.Behavior->Aggregation;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetConditionType(
    _In_ IPropertyDescription2 *Interface,
    _Out_ PROPDESC_CONDITION_TYPE *Type,
    _Out_ CONDITION_OPERATION *Operation)
{
    const PROPERTY_BEHAVIOR *Behavior = DescriptionFromInterface(Interface)->Info.Behavior;

    if (!Type || !Operation)
        return E_POINTER;
    *Type = Behavior->Condition;
    *Operation = Behavior->Operation;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetSortDescriptionLabel(
    _In_ IPropertyDescription2 *Interface,
    _In_ BOOL Descending,
    _Outptr_ PWSTR *Label)
{
    static const UINT Labels[][2] =
    {
        { IDS_ASCENDING, IDS_DESCENDING },
        { IDS_A_FIRST, IDS_Z_FIRST },
        { IDS_LOWEST, IDS_HIGHEST },
        { IDS_SMALLEST, IDS_LARGEST },
        { IDS_OLDEST, IDS_NEWEST }
    };
    PROPDESC_SORTDESCRIPTION Sort = DescriptionFromInterface(Interface)->Info.Behavior->Sort;
    return LoadPropertyString(Labels[Sort][!!Descending], Label);
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetRelativeDescription(
    _In_ IPropertyDescription2 *Interface,
    _In_ REFPROPVARIANT First,
    _In_ REFPROPVARIANT Second,
    _Outptr_ PWSTR *FirstText,
    _Outptr_ PWSTR *SecondText)
{
    const PROPERTY_BEHAVIOR *Behavior = DescriptionFromInterface(Interface)->Info.Behavior;
    UINT Less = IDS_DIFFERENT, More = IDS_DIFFERENT;
    int Order;
    HRESULT hr;

    if (!FirstText || !SecondText)
        return E_POINTER;
    *FirstText = NULL;
    *SecondText = NULL;
    if (!First || !Second || First->vt == VT_EMPTY || Second->vt == VT_EMPTY)
        return E_INVALIDARG;

    if (First->vt == VT_FILETIME && Second->vt == VT_FILETIME)
        Order = CompareFileTime(&First->filetime, &Second->filetime);
    else
        Order = PropVariantCompareEx(First, Second, PVCU_DEFAULT, PVCF_DEFAULT);

    if (!Order)
    {
        Less = More = IDS_SAME;
    }
    else if (First->vt == Second->vt && First->vt == DescriptionFromInterface(Interface)->Info.Type)
    {
        switch (Behavior->Relative)
        {
            case PDRDT_DATE:
                Less = IDS_OLDER;
                More = IDS_NEWER;
                break;
            case PDRDT_SIZE:
                Less = IDS_SMALLER;
                More = IDS_LARGER;
                break;
            case PDRDT_REVISION:
                Less = IDS_EARLIER;
                More = IDS_LATER;
                break;
            case PDRDT_RATE:
                Less = IDS_SLOWER;
                More = IDS_FASTER;
                break;
            default:
                break;
        }
    }

    hr = LoadPropertyString(Order <= 0 ? Less : More, FirstText);
    if (FAILED(hr))
        return hr;
    hr = LoadPropertyString(Order <= 0 ? More : Less, SecondText);
    if (FAILED(hr))
    {
        CoTaskMemFree(*FirstText);
        *FirstText = NULL;
    }
    return hr;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetEnumTypeList(
    _In_ IPropertyDescription2 *Interface,
    _In_ REFIID Id,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    return E_NOTIMPL;
}

static
HRESULT
STDMETHODCALLTYPE
Description_GetImageReferenceForValue(
    _In_ IPropertyDescription2 *Interface,
    _In_ REFPROPVARIANT Value,
    _Outptr_ PWSTR *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    return E_FAIL;
}

static
HRESULT
STDMETHODCALLTYPE
Description_IsValueCanonical(
    _In_ IPropertyDescription2 *Interface,
    _In_ REFPROPVARIANT Value)
{
    VARTYPE Type = DescriptionFromInterface(Interface)->Info.Type;

    if (!Value)
        return E_POINTER;
    if (Value->vt == VT_EMPTY)
        return S_OK;
    if (Value->vt != Type)
        return S_FALSE;

    switch (Type)
    {
        case VT_LPWSTR:
            return Value->pwszVal && *Value->pwszVal ? S_OK : S_FALSE;
        case VT_VECTOR | VT_LPWSTR:
            return Value->calpwstr.cElems ? S_OK : S_FALSE;
        case VT_FILETIME:
            return Value->filetime.dwHighDateTime || Value->filetime.dwLowDateTime ? S_OK : S_FALSE;
        default:
            return S_OK;
    }
}

static
HRESULT
STDMETHODCALLTYPE
Description_CoerceToCanonicalValue(
    _In_ IPropertyDescription2 *Interface,
    _Inout_ PROPVARIANT *Value)
{
    VARTYPE Type = DescriptionFromInterface(Interface)->Info.Type;
    PROPVARIANT Converted;
    HRESULT hr;

    if (!Value)
        return E_POINTER;
    if (Description_IsValueCanonical(Interface, Value) == S_OK)
        return S_OK;

    PropVariantInit(&Converted);
    if (Value->vt == Type || Value->vt == VT_NULL)
        return PropVariantClear(Value);

    if (Type == (VT_VECTOR | VT_LPWSTR) && Value->vt == VT_LPWSTR)
    {
        PCWSTR Text = Value->pwszVal;
        if (!Text || !*Text)
            return PropVariantClear(Value);
        hr = InitPropVariantFromStringVector(&Text, 1, &Converted);
    }
    else
    {
        hr = PropVariantChangeType(&Converted, Value, 0, Type);
    }

    if (SUCCEEDED(hr))
    {
        PropVariantClear(Value);
        *Value = Converted;
    }
    else
    {
        PropVariantClear(&Converted);
    }
    return hr;
}

static
HRESULT
FormatDate(
    _In_ const FILETIME *Time,
    _In_ PROPDESC_FORMAT_FLAGS Flags,
    _Outptr_ PWSTR *Result)
{
    FILETIME Local;
    SYSTEMTIME System;
    WCHAR Buffer[256];
    int Length = 0;

    if (!FileTimeToLocalFileTime(Time, &Local) || !FileTimeToSystemTime(&Local, &System))
        return E_INVALIDARG;

    if (!(Flags & PDFF_HIDEDATE))
    {
        DWORD Format = (Flags & PDFF_LONGDATE) ? DATE_LONGDATE : DATE_SHORTDATE;
        Length = GetDateFormatW(LOCALE_USER_DEFAULT, Format, &System, NULL, Buffer, ARRAYSIZE(Buffer));
        if (!Length)
            return HRESULT_FROM_WIN32(GetLastError());
        Length -= 1;
    }

    if (!(Flags & PDFF_HIDETIME))
    {
        DWORD Format = (Flags & PDFF_LONGTIME) ? 0 : TIME_NOSECONDS;
        int Count;

        if (Length >= (int)ARRAYSIZE(Buffer) - 1)
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        if (Length)
            Buffer[Length++] = L' ';
        Count = GetTimeFormatW(LOCALE_USER_DEFAULT, Format, &System, NULL,
                               Buffer + Length, ARRAYSIZE(Buffer) - Length);
        if (!Count)
            return HRESULT_FROM_WIN32(GetLastError());
        Length += Count - 1;
    }
    return CopyString(Buffer, Length, Result);
}

static
HRESULT
FormatSize(
    _In_ ULONGLONG Bytes,
    _In_ BOOL AlwaysKB,
    _Outptr_ PWSTR *Result)
{
    static const UINT Units[] =
    {
        IDS_BYTES, IDS_KB, IDS_MB, IDS_GB, IDS_TB, IDS_PB, IDS_EB
    };
    NUMBERFMTW Format = {0};
    WCHAR Decimal[8], Thousands[8], Digits[32], Number[96], Text[128];
    ULONGLONG Scale = 1, Whole, Remainder;
    UINT Unit = 0, Index;
    PWSTR Suffix;
    HRESULT hr;
    int Length;

    if (AlwaysKB)
    {
        Unit = 1;
        Whole = Bytes / 1024 + (Bytes % 1024 != 0);
    }
    else
    {
        if (Bytes >= 1024)
        {
            do
            {
                Scale *= 1024;
                Unit++;
            } while (Unit + 1 < ARRAYSIZE(Units) && Bytes / Scale >= 1000);

            Format.NumDigits = Bytes / Scale < 10 ? 2 : Bytes / Scale < 100 ? 1 : 0;
        }
        Whole = Bytes / Scale;
    }

    /* Truncate the fractional digits before applying the user's number format. */
    Length = swprintf(Digits, ARRAYSIZE(Digits), L"%I64u", Whole);
    if (Length < 0)
        return E_FAIL;
    if (Format.NumDigits)
    {
        Digits[Length++] = L'.';
        Remainder = Bytes % Scale;
        for (Index = 0; Index < Format.NumDigits; Index++)
        {
            Remainder *= 10;
            Digits[Length++] = L'0' + (WCHAR)(Remainder / Scale);
            Remainder %= Scale;
        }
        Digits[Length] = UNICODE_NULL;
    }

    if (!GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SDECIMAL, Decimal, ARRAYSIZE(Decimal)) ||
        !GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_STHOUSAND, Thousands, ARRAYSIZE(Thousands)))
    {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    Format.LeadingZero = 1;
    Format.Grouping = AlwaysKB ? 3 : 0;
    Format.lpDecimalSep = Decimal;
    Format.lpThousandSep = Thousands;
    if (!GetNumberFormatW(LOCALE_USER_DEFAULT, 0, Digits, &Format, Number, ARRAYSIZE(Number)))
        return HRESULT_FROM_WIN32(GetLastError());

    hr = LoadPropertyString(Units[Unit], &Suffix);
    if (FAILED(hr))
        return hr;
    Length = swprintf(Text, ARRAYSIZE(Text), L"%s %s", Number, Suffix);
    CoTaskMemFree(Suffix);
    if (Length < 0)
        return E_FAIL;
    return CopyString(Text, Length, Result);
}

static
HRESULT
FormatStrings(
    _In_ const CALPWSTR *Strings,
    _Outptr_ PWSTR *Result)
{
    SIZE_T Length = 1;
    ULONG Index;
    PWSTR Cursor;

    for (Index = 0; Index < Strings->cElems; Index++)
    {
        SIZE_T Chars;
        if (!Strings->pElems || !Strings->pElems[Index])
            return E_INVALIDARG;
        Chars = wcslen(Strings->pElems[Index]) + (Index ? 2 : 0);
        if (Chars > SIZE_MAX / sizeof(WCHAR) - Length)
            return E_OUTOFMEMORY;
        Length += Chars;
    }

    *Result = CoTaskMemAlloc(Length * sizeof(WCHAR));
    if (!*Result)
        return E_OUTOFMEMORY;

    Cursor = *Result;
    for (Index = 0; Index < Strings->cElems; Index++)
    {
        SIZE_T Chars = wcslen(Strings->pElems[Index]);
        if (Index)
        {
            *Cursor++ = L';';
            *Cursor++ = L' ';
        }
        CopyMemory(Cursor, Strings->pElems[Index], Chars * sizeof(WCHAR));
        Cursor += Chars;
    }
    *Cursor = UNICODE_NULL;
    return S_OK;
}

static
HRESULT
FormatValue(
    _In_opt_ const PROPERTY_INFO *Info,
    _In_ REFPROPVARIANT Value,
    _In_ PROPDESC_FORMAT_FLAGS Flags,
    _Outptr_ PWSTR *Result)
{
    VARIANT Number;
    HRESULT hr;

    if (Info && Info->Behavior->Grouping == PDGR_SIZE)
    {
        ULONGLONG Bytes = 0;

        PropVariantToUInt64(Value, &Bytes);
        return FormatSize(Bytes, (Flags & PDFF_ALWAYSKB) != 0, Result);
    }

    if (Info && Info->Type == VT_FILETIME)
    {
        if (Value->vt != VT_FILETIME)
            return E_INVALIDARG;
        return FormatDate(&Value->filetime, Flags, Result);
    }

    if (Value->vt == VT_LPWSTR || Value->vt == VT_BSTR || Value->vt == VT_LPSTR)
        return PropVariantToStringAlloc(Value, Result);

    if (Value->vt == (VT_VECTOR | VT_LPWSTR))
        return FormatStrings(&Value->calpwstr, Result);

    VariantInit(&Number);
    hr = PropVariantToVariant(Value, &Number);
    if (SUCCEEDED(hr))
        hr = VariantChangeType(&Number, &Number, 0, VT_BSTR);
    if (SUCCEEDED(hr))
        hr = CopyString(V_BSTR(&Number), SysStringLen(V_BSTR(&Number)), Result);
    VariantClear(&Number);
    return hr;
}

static
HRESULT
FormatProperty(
    _In_opt_ const PROPERTY_INFO *Info,
    _In_ REFPROPVARIANT Value,
    _In_ PROPDESC_FORMAT_FLAGS Flags,
    _Outptr_ PWSTR *Result)
{
    PWSTR Text, Label;
    SIZE_T Length;
    HRESULT hr;

    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!Value)
        return E_INVALIDARG;
    if (Value->vt == VT_EMPTY || Value->vt == VT_NULL)
    {
        if ((Flags & PDFF_USEEDITINVITATION) && Info)
            return GetInvitation(Info, Result);

        hr = CopyString(L"", 0, Result);
        return FAILED(hr) ? hr : S_FALSE;
    }

    hr = FormatValue(Info, Value, Flags, &Text);
    if (FAILED(hr))
        return hr;
    if (!Text)
        return E_FAIL;
    if (!(Flags & PDFF_PREFIXNAME) || !Info || !Info->Label)
    {
        *Result = Text;
        return S_OK;
    }

    hr = LoadPropertyString(Info->Label, &Label);
    if (SUCCEEDED(hr))
    {
        Length = wcslen(Label) + 2 + wcslen(Text) + 1;
        if (Length <= SIZE_MAX / sizeof(**Result))
            *Result = CoTaskMemAlloc(Length * sizeof(**Result));
        if (*Result)
            swprintf(*Result, Length, L"%s: %s", Label, Text);
        else
            hr = E_OUTOFMEMORY;
        CoTaskMemFree(Label);
    }
    CoTaskMemFree(Text);
    return hr;
}

static
HRESULT
STDMETHODCALLTYPE
Description_FormatForDisplay(
    _In_ IPropertyDescription2 *Interface,
    _In_ REFPROPVARIANT Value,
    _In_ PROPDESC_FORMAT_FLAGS Flags,
    _Outptr_ PWSTR *Result)
{
    return FormatProperty(&DescriptionFromInterface(Interface)->Info, Value, Flags, Result);
}

HRESULT
WINAPI
PSFormatForDisplayAlloc(
    _In_ REFPROPERTYKEY Key,
    _In_ REFPROPVARIANT Value,
    _In_ PROPDESC_FORMAT_FLAGS Flags,
    _Outptr_ PWSTR *Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!Key)
        return E_INVALIDARG;
    return FormatProperty(FindPropertyByKey(Key), Value, Flags, Result);
}

HRESULT
WINAPI
PSFormatForDisplay(
    _In_ REFPROPERTYKEY Key,
    _In_ REFPROPVARIANT Value,
    _In_ PROPDESC_FORMAT_FLAGS Flags,
    _Out_writes_(Capacity) PWSTR Buffer,
    _In_ DWORD Capacity)
{
    PWSTR Text;
    HRESULT hr;
    SIZE_T Length;

    if (!Buffer || !Capacity)
        return E_INVALIDARG;
    *Buffer = UNICODE_NULL;

    hr = PSFormatForDisplayAlloc(Key, Value, Flags, &Text);
    if (SUCCEEDED(hr))
    {
        Length = wcslen(Text);
        if (Length < Capacity)
            CopyMemory(Buffer, Text, (Length + 1) * sizeof(*Buffer));
        else
            hr = HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        CoTaskMemFree(Text);
    }
    return hr;
}

static const IPropertyDescription2Vtbl DescriptionVtbl =
{
    Description_QueryInterface,
    Description_AddRef,
    Description_Release,
    Description_GetPropertyKey,
    Description_GetCanonicalName,
    Description_GetPropertyType,
    Description_GetDisplayName,
    Description_GetEditInvitation,
    Description_GetTypeFlags,
    Description_GetViewFlags,
    Description_GetDefaultColumnWidth,
    Description_GetDisplayType,
    Description_GetColumnState,
    Description_GetGroupingRange,
    Description_GetRelativeDescriptionType,
    Description_GetRelativeDescription,
    Description_GetSortDescription,
    Description_GetSortDescriptionLabel,
    Description_GetAggregationType,
    Description_GetConditionType,
    Description_GetEnumTypeList,
    Description_CoerceToCanonicalValue,
    Description_FormatForDisplay,
    Description_IsValueCanonical,
    Description_GetImageReferenceForValue
};

HRESULT
PropertyDescription_Create(
    _In_ PCWSTR Name,
    _In_ PROPDESC_VIEW_FLAGS SetFlags,
    _In_ PROPDESC_VIEW_FLAGS ClearFlags,
    _In_ UINT Width,
    _Outptr_ IPropertyDescription **Result)
{
    static const PROPERTY_BEHAVIOR LiteralBehavior =
    {
        PDDT_STRING, 0, PDGR_DISCRETE, PDRDT_GENERAL,
        PDSD_GENERAL, PDAT_DEFAULT, PDCOT_NONE, COP_EQUAL
    };
    const PROPERTY_INFO *Info = NULL;
    PROPERTY_DESCRIPTION *Description;
    PROPERTYKEY Key;
    SIZE_T Extra = 0;
    HRESULT hr;

    *Result = NULL;
    if (*Name == L'{')
    {
        hr = PSPropertyKeyFromString(Name, &Key);
        if (FAILED(hr))
            return hr;
        Extra = (wcslen(Name) + 1) * sizeof(WCHAR);
        if (Extra > SIZE_MAX - sizeof(*Description))
            return E_OUTOFMEMORY;
    }
    else
    {
        Info = FindPropertyByName(Name);
        if (!Info)
            return TYPE_E_ELEMENTNOTFOUND;
    }

    Description = CoTaskMemAlloc(sizeof(*Description) + Extra);
    if (!Description)
        return E_OUTOFMEMORY;

    Description->Interface.lpVtbl = &DescriptionVtbl;
    Description->References = 1;
    if (Info)
    {
        Description->Info = *Info;
        Description->Info.Flags |= PDTF_ISSYSTEMPROPERTY;
    }
    else
    {
        /* Literal keys retain their spelling even when the key has a registered name. */
        ZeroMemory(&Description->Info, sizeof(Description->Info));
        Description->LiteralKey = Key;
        Description->Info.Key = &Description->LiteralKey;
        CopyMemory(Description + 1, Name, Extra);
        Description->Info.Name = (PCWSTR)(Description + 1);
        Description->Info.Width = 20;
        Description->Info.Behavior = &LiteralBehavior;
    }

    Description->Info.View = (Description->Info.View & ~ClearFlags) | SetFlags;
    if (Width)
        Description->Info.Width = Width;
    *Result = (IPropertyDescription *)&Description->Interface;
    return S_OK;
}

HRESULT
WINAPI
PSGetPropertyDescriptionByName(
    _In_ PCWSTR Name,
    _In_ REFIID Id,
    _COM_Outptr_ void **Result)
{
    IPropertyDescription *Description;
    HRESULT hr;

    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!Name || !Id)
        return E_INVALIDARG;

    hr = PropertyDescription_Create(Name, 0, 0, 0, &Description);
    if (SUCCEEDED(hr))
    {
        hr = IPropertyDescription_QueryInterface(Description, Id, Result);
        IPropertyDescription_Release(Description);
    }
    return hr;
}

HRESULT
WINAPI
PSGetPropertyDescription(
    _In_ REFPROPERTYKEY Key,
    _In_ REFIID Id,
    _COM_Outptr_ void **Result)
{
    const PROPERTY_INFO *Info;

    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!Key || !Id)
        return E_INVALIDARG;

    Info = FindPropertyByKey(Key);
    if (!Info)
        return TYPE_E_ELEMENTNOTFOUND;
    return PSGetPropertyDescriptionByName(Info->Name, Id, Result);
}

#endif

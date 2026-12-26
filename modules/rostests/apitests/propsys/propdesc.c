/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT
 * PURPOSE:     Property names, descriptions and shell metadata
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#define COBJMACROS
#include <apitest.h>
#include <propsys.h>
#include <initguid.h>
#include <propkey.h>

static const PROPERTYKEY UnknownKey =
    { { 0xa509d965, 0x5a4b, 0x4282, { 0xbe, 0x34, 0xba, 0x2b, 0xd0, 0x07, 0x91, 0xaa } }, 42 };

static
void
CheckProperty(
    _In_ PCWSTR Name,
    _In_ const PROPERTYKEY *Expected,
    _In_ VARTYPE ExpectedType)
{
    PROPERTYKEY Key;
    PWSTR Text = NULL;
    IPropertyDescription *Description = NULL;
    VARTYPE Type = VT_EMPTY;
    HRESULT hr;

    hr = PSGetPropertyKeyFromName(Name, &Key);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    ok(IsEqualPropertyKey(Key, *Expected), "Wrong property key for %ls\n", Name);

    hr = PSGetNameFromPropertyKey(Expected, &Text);
    ok_hex(hr, S_OK);
    if (Text)
    {
        ok_wstr(Text, Name);
        CoTaskMemFree(Text);
    }

    hr = PSGetPropertyDescription(Expected, &IID_IPropertyDescription, (void **)&Description);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    ZeroMemory(&Key, sizeof(Key));
    ok_hex(IPropertyDescription_GetPropertyKey(Description, &Key), S_OK);
    ok(IsEqualPropertyKey(Key, *Expected), "Description key differs for %ls\n", Name);
    ok_hex(IPropertyDescription_GetPropertyType(Description, &Type), S_OK);
    ok_int(Type, ExpectedType);
    Text = NULL;
    ok_hex(IPropertyDescription_GetCanonicalName(Description, &Text), S_OK);
    if (Text)
    {
        ok_wstr(Text, Name);
        CoTaskMemFree(Text);
    }
    IPropertyDescription_Release(Description);
}

static void TestNames(void)
{
    static const struct
    {
        PCWSTR Alias;
        const PROPERTYKEY *Key;
    } Aliases[] =
    {
        { L"Name", &PKEY_ItemNameDisplay },
        { L"sIzE", &PKEY_Size },
        { L"Type", &PKEY_ItemTypeText },
        { L"Write", &PKEY_DateModified },
        { L"Create", &PKEY_DateCreated },
        { L"Access", &PKEY_DateAccessed },
        { L"Attributes", &PKEY_FileAttributes },
        { L"DocTitle", &PKEY_Title },
        { L"DocAuthor", &PKEY_Author },
        { L"DocComments", &PKEY_Comment },
        { L"Artist", &PKEY_Music_Artist },
        { L"Album", &PKEY_Music_AlbumTitle },
        { L"Year", &PKEY_Media_Year },
        { L"Track", &PKEY_Music_TrackNumber },
        { L"Duration", &PKEY_Media_Duration },
        { L"Bitrate", &PKEY_Audio_EncodingBitrate },
        { L"Dimensions", &PKEY_Image_Dimensions },
        { L"WhenTaken", &PKEY_Photo_DateTaken },
        { L"CameraModel", &PKEY_Photo_CameraModel },
        { L"Protected", &PKEY_DRM_IsProtected }
    };
    static const PCWSTR Missing[] =
    {
        L"", L"System.DoesNotExist", L"system.size", L"System.size", L"System.Size ", L"Title"
    };
    PROPERTYKEY Key;
    UINT Index;
    PWSTR Text = (PWSTR)0xdeadbeef;
    void *Result = (void *)0xdeadbeef;

    CheckProperty(L"System.Null", &PKEY_Null, VT_NULL);
    CheckProperty(L"System.ItemNameDisplay", &PKEY_ItemNameDisplay, VT_LPWSTR);
    CheckProperty(L"System.ItemTypeText", &PKEY_ItemTypeText, VT_LPWSTR);
    CheckProperty(L"System.Size", &PKEY_Size, VT_UI8);
    CheckProperty(L"System.DateModified", &PKEY_DateModified, VT_FILETIME);
    CheckProperty(L"System.FileAttributes", &PKEY_FileAttributes, VT_UI4);
    CheckProperty(L"System.Author", &PKEY_Author, VT_VECTOR | VT_LPWSTR);
    CheckProperty(L"System.Audio.SampleRate", &PKEY_Audio_SampleRate, VT_UI4);
    CheckProperty(L"System.DRM.IsProtected", &PKEY_DRM_IsProtected, VT_BOOL);
    CheckProperty(L"System.StorageProviderState", &PKEY_StorageProviderState, VT_UI4);
    CheckProperty(L"System.OfflineAvailability", &PKEY_OfflineAvailability, VT_UI4);
    CheckProperty(L"System.OfflineStatus", &PKEY_OfflineStatus, VT_UI4);
    CheckProperty(L"System.SharedWith", &PKEY_SharedWith, VT_VECTOR | VT_LPWSTR);
    CheckProperty(L"System.Volume.BitLockerProtection", &PKEY_Volume_BitLockerProtection, VT_I4);
    CheckProperty(L"System.Computer.DecoratedFreeSpace", &PKEY_Computer_DecoratedFreeSpace, VT_VECTOR | VT_UI8);
    CheckProperty(L"System.LayoutPattern.PlaceHolder", &PKEY_LayoutPattern_PlaceHolder, VT_NULL);
    CheckProperty(L"System.PropList.SetDefaultsFor", &PKEY_PropList_SetDefaultsFor, VT_LPWSTR);
    CheckProperty(L"System.PropList.PreviewTitle", &PKEY_PropList_PreviewTitle, VT_LPWSTR);
    CheckProperty(L"System.PropList.PreviewDetails", &PKEY_PropList_PreviewDetails, VT_LPWSTR);

    for (Index = 0; Index < ARRAYSIZE(Aliases); Index++)
    {
        ok_hex(PSGetPropertyKeyFromName(Aliases[Index].Alias, &Key), S_OK);
        ok(IsEqualPropertyKey(Key, *Aliases[Index].Key), "Alias %ls\n", Aliases[Index].Alias);
    }

    for (Index = 0; Index < ARRAYSIZE(Missing); Index++)
    {
        Key = PKEY_Size;
        ok_hex(PSGetPropertyKeyFromName(Missing[Index], &Key), TYPE_E_ELEMENTNOTFOUND);
        ok(IsEqualPropertyKey(Key, PKEY_Null), "Expected a cleared key for %ls\n", Missing[Index]);
        Result = (void *)0xdeadbeef;
        ok_hex(PSGetPropertyDescriptionByName(Missing[Index], &IID_IPropertyDescription, &Result),
               TYPE_E_ELEMENTNOTFOUND);
        ok_ptr(Result, NULL);
    }

    ok_hex(PSGetNameFromPropertyKey(&UnknownKey, &Text), TYPE_E_ELEMENTNOTFOUND);
    ok_ptr(Text, NULL);
    Result = (void *)0xdeadbeef;
    ok_hex(PSGetPropertyDescription(&UnknownKey, &IID_IPropertyDescription, &Result),
           TYPE_E_ELEMENTNOTFOUND);
    ok_ptr(Result, NULL);
    Result = (void *)0xdeadbeef;
    ok_hex(PSGetPropertyDescription(&PKEY_Size, &IID_IPropertyStore, &Result), E_NOINTERFACE);
    ok_ptr(Result, NULL);
}

static void TestDescription(void)
{
    IPropertyDescription *Description = NULL;
    IPropertyDescription2 *Second = NULL;
    IUnknown *Identity = NULL;
    IPropertySystem *System = NULL;
    PROPDESC_TYPE_FLAGS Type;
    PROPDESC_VIEW_FLAGS Flags;
    PROPDESC_DISPLAYTYPE Display;
    PROPDESC_GROUPING_RANGE Grouping;
    PROPDESC_AGGREGATION_TYPE Aggregation;
    PROPDESC_SORTDESCRIPTION Sort;
    PROPVARIANT Value, Other;
    PWSTR Smaller = NULL, Larger = NULL;
    UINT Width;
    PWSTR Text = NULL, Label = NULL;
    HRESULT hr;

    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&System);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = IPropertySystem_GetPropertyDescriptionByName(System, L"Size", &IID_IPropertyDescription,
                                                       (void **)&Description);
    IPropertySystem_Release(System);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    hr = IPropertyDescription_QueryInterface(Description, &IID_IPropertyDescription2, (void **)&Second);
    ok_hex(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        hr = IPropertyDescription2_QueryInterface(Second, &IID_IUnknown, (void **)&Identity);
        ok_hex(hr, S_OK);
        if (SUCCEEDED(hr))
        {
            ok_ptr(Identity, Description);
            IUnknown_Release(Identity);
        }
        IPropertyDescription2_Release(Second);
    }

    ok_hex(IPropertyDescription_GetCanonicalName(Description, &Text), S_OK);
    ok_wstr(Text, L"System.Size");
    CoTaskMemFree(Text);
    ok_hex(IPropertyDescription_GetTypeFlags(Description, PDTF_ISINNATE | PDTF_ISGROUP, &Type), S_OK);
    ok_hex(Type, PDTF_ISINNATE);
    ok_hex(IPropertyDescription_GetViewFlags(Description, &Flags), S_OK);
    ok_hex(Flags, PDVF_SORTDESCENDING | PDVF_RIGHTALIGN);
    ok_hex(IPropertyDescription_GetDefaultColumnWidth(Description, &Width), S_OK);
    ok_int(Width, 10);
    ok_hex(IPropertyDescription_GetDisplayType(Description, &Display), S_OK);
    ok_int(Display, PDDT_NUMBER);
    ok_hex(IPropertyDescription_GetGroupingRange(Description, &Grouping), S_OK);
    ok_int(Grouping, PDGR_SIZE);
    ok_hex(IPropertyDescription_GetSortDescription(Description, &Sort), S_OK);
    ok_int(Sort, PDSD_SMALLEST_BIGGEST);
    ok_hex(IPropertyDescription_GetAggregationType(Description, &Aggregation), S_OK);
    ok_int(Aggregation, PDAT_SUM);

    PropVariantInit(&Value);
    ok_hex(IPropertyDescription_IsValueCanonical(Description, &Value), S_OK);
    Value.vt = VT_UI4;
    Value.ulVal = 1234;
    ok_hex(IPropertyDescription_IsValueCanonical(Description, &Value), S_FALSE);
    ok_hex(IPropertyDescription_CoerceToCanonicalValue(Description, &Value), S_OK);
    ok_int(Value.vt, VT_UI8);
    ok_int(Value.uhVal.QuadPart, 1234);
    ok_hex(IPropertyDescription_IsValueCanonical(Description, &Value), S_OK);
    PropVariantInit(&Other);
    ok_hex(IPropertyDescription_GetRelativeDescription(Description, &Value, &Other, &Smaller, &Larger),
           E_INVALIDARG);
    ok_ptr(Smaller, NULL);
    ok_ptr(Larger, NULL);
    Other.vt = VT_UI8;
    Other.uhVal.QuadPart = 4096;
    ok_hex(IPropertyDescription_GetRelativeDescription(Description, &Value, &Other, &Smaller, &Larger),
           S_OK);
    ok(Smaller && Larger && wcscmp(Smaller, Larger), "Expected different size labels\n");
    CoTaskMemFree(Smaller);
    CoTaskMemFree(Larger);
    ok_hex(IPropertyDescription_GetDisplayName(Description, &Label), S_OK);
    Text = NULL;
    ok_hex(IPropertyDescription_FormatForDisplay(Description, &Value, PDFF_PREFIXNAME, &Text), S_OK);
    ok(Label && *Label && Text && wcsstr(Text, Label) && wcslen(Text) > wcslen(Label),
       "Expected a labeled file size\n");
    CoTaskMemFree(Label);
    CoTaskMemFree(Text);
    PropVariantClear(&Value);
    IPropertyDescription_Release(Description);
}

static void TestLiteral(void)
{
    static const WCHAR Literal[] = L"{b725f130-47ef-101a-a5f1-02608c9eebac} 12";
    IPropertyDescription *Description = NULL;
    PROPERTYKEY Key;
    PWSTR Text = NULL;
    VARTYPE Type = VT_NULL;
    HRESULT hr;

    ok_hex(PSGetPropertyKeyFromName(Literal, &Key), S_OK);
    ok(IsEqualPropertyKey(Key, PKEY_Size), "Literal size key mismatch\n");
    hr = PSGetPropertyDescriptionByName(Literal, &IID_IPropertyDescription, (void **)&Description);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    ok_hex(IPropertyDescription_GetCanonicalName(Description, &Text), S_OK);
    ok_wstr(Text, Literal);
    CoTaskMemFree(Text);
    ok_hex(IPropertyDescription_GetPropertyType(Description, &Type), S_OK);
    ok_int(Type, VT_EMPTY);
    Text = (PWSTR)0xdeadbeef;
    ok_hex(IPropertyDescription_GetDisplayName(Description, &Text), E_FAIL);
    ok_ptr(Text, NULL);
    ok_hex(IPropertyDescription_GetEditInvitation(Description, &Text), S_FALSE);
    ok(Text && *Text, "Expected the default edit invitation\n");
    CoTaskMemFree(Text);
    IPropertyDescription_Release(Description);
}

static void TestFormatting(void)
{
    WCHAR Buffer[64];
    WCHAR Title[] = L"Report";
    WCHAR First[] = L"John", Second[] = L"Ada";
    PWSTR Authors[] = { First, Second };
    PWSTR Text = NULL;
    PROPVARIANT Value;
    HRESULT hr;

    PropVariantInit(&Value);
    hr = PSFormatForDisplayAlloc(&PKEY_Size, &Value, PDFF_DEFAULT, &Text);
    ok_hex(hr, S_FALSE);
    ok(Text && !*Text, "Expected an allocated empty string\n");
    CoTaskMemFree(Text);

    Text = NULL;
    hr = PSFormatForDisplayAlloc(&PKEY_FileAttributes, &Value, PDFF_USEEDITINVITATION, &Text);
    ok_hex(hr, S_FALSE);
    ok(Text && *Text, "Missing fallback edit invitation\n");
    CoTaskMemFree(Text);

    Value.vt = VT_LPWSTR;
    Value.pwszVal = Title;
    Buffer[0] = L'?';
    ok_hex(PSFormatForDisplay(&PKEY_Title, &Value, PDFF_DEFAULT, Buffer, 6),
           HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER));
    ok_int(Buffer[0], 0);
    ok_hex(PSFormatForDisplay(&PKEY_Title, &Value, PDFF_DEFAULT, Buffer, 7), S_OK);
    ok_wstr(Buffer, Title);

    Value.vt = VT_VECTOR | VT_LPWSTR;
    Value.calpwstr.cElems = ARRAYSIZE(Authors);
    Value.calpwstr.pElems = Authors;
    ok_hex(PSFormatForDisplay(&PKEY_Author, &Value, PDFF_DEFAULT, Buffer, ARRAYSIZE(Buffer)), S_OK);
    ok_wstr(Buffer, L"John; Ada");

    Value.vt = VT_UI8;
    Value.uhVal.QuadPart = 1234;
    ok_hex(PSFormatForDisplay(&PKEY_Size, &Value, PDFF_DEFAULT, Buffer, ARRAYSIZE(Buffer)), S_OK);
    ok(Buffer[0] == L'1' && wcsstr(Buffer, L"20"), "Unexpected size %ls\n", Buffer);
    ok_hex(PSFormatForDisplay(&PKEY_Size, &Value, PDFF_ALWAYSKB, Buffer, ARRAYSIZE(Buffer)), S_OK);
    ok(Buffer[0] == L'2', "Expected size rounded up to 2 KB, got %ls\n", Buffer);
    Value.uhVal.QuadPart = 0xffffffff;
    ok_hex(PSFormatForDisplay(&PKEY_Size, &Value, PDFF_DEFAULT, Buffer, ARRAYSIZE(Buffer)), S_OK);
    ok(Buffer[0] == L'3' && wcsstr(Buffer, L"99"), "Unexpected size %ls\n", Buffer);

    Value.vt = VT_FILETIME;
    GetSystemTimeAsFileTime(&Value.filetime);
    ok_hex(PSFormatForDisplay(&PKEY_DateModified, &Value, PDFF_HIDETIME, Buffer, ARRAYSIZE(Buffer)), S_OK);
    ok(*Buffer != 0, "Missing formatted date\n");
    ok_hex(PSFormatForDisplay(&PKEY_DateModified, &Value, PDFF_HIDEDATE, Buffer, ARRAYSIZE(Buffer)), S_OK);
    ok(*Buffer != 0, "Missing formatted time\n");
    ok_hex(PSFormatForDisplay(&PKEY_DateModified, &Value, PDFF_DEFAULT, Buffer, ARRAYSIZE(Buffer)), S_OK);
    ok(*Buffer != 0, "Missing formatted date and time\n");
}

START_TEST(propdesc)
{
    HRESULT hr = CoInitialize(NULL);
    if (SUCCEEDED(hr))
    {
        TestNames();
        TestDescription();
        TestLiteral();
        TestFormatting();
        CoUninitialize();
    }
    else
        ok_hex(hr, S_OK);
}

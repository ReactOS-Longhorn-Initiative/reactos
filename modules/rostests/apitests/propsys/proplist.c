/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT
 * PURPOSE:     Property list parsing, view overrides and COM ownership
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#define COBJMACROS
#include <apitest.h>
#include <propsys.h>

static
void
CheckEntry(
    _In_ IPropertyDescriptionList *List,
    _In_ UINT Index,
    _In_ PCWSTR Expected,
    _In_ PROPDESC_VIEW_FLAGS ExpectedFlags,
    _In_ UINT ExpectedWidth)
{
    IPropertyDescription *Description = NULL;
    PROPDESC_VIEW_FLAGS Flags;
    PWSTR Name = NULL;
    UINT Width;
    HRESULT hr;

    hr = IPropertyDescriptionList_GetAt(List, Index, &IID_IPropertyDescription, (void **)&Description);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    ok_hex(IPropertyDescription_GetCanonicalName(Description, &Name), S_OK);
    ok_wstr(Name, Expected);
    CoTaskMemFree(Name);
    ok_hex(IPropertyDescription_GetViewFlags(Description, &Flags), S_OK);
    ok_hex(Flags, ExpectedFlags);
    ok_hex(IPropertyDescription_GetDefaultColumnWidth(Description, &Width), S_OK);
    ok_int(Width, ExpectedWidth);
    IPropertyDescription_Release(Description);
}

static void TestParsing(void)
{
    static const struct
    {
        PCWSTR Text;
        HRESULT Status;
        UINT Count;
    } Cases[] =
    {
        { NULL, E_INVALIDARG, 0 },
        { L"", E_FAIL, 0 },
        { L"System.Size", E_FAIL, 0 },
        { L" prop:System.Size", E_FAIL, 0 },
        { L"prop:", S_OK, 0 },
        { L"PrOp:;;Size;;Type;", S_OK, 2 },
        { L"prop:System.Size;System.Size", S_OK, 2 },
        { L"prop: System.Size;System.Title ", INPLACE_S_TRUNCATED, 0 },
        { L"prop:System.Size,System.Title", INPLACE_S_TRUNCATED, 0 },
        { L"prop:System.Missing", INPLACE_S_TRUNCATED, 0 },
        { L"prop:System.Missing;Size;System.Title;Unknown", INPLACE_S_TRUNCATED, 2 },
        { L"prop:{b725f130-47ef-101a-a5f1-02608c9eebac} 12;System.Size", S_OK, 2 },
        { L"prop:Size;(bad)Type;System.Title", S_OK, 1 }
    };
    UINT Index, Count;
    HRESULT hr;
    void *Result = (void *)0xdeadbeef;

    ok_hex(PSGetPropertyDescriptionListFromString(L"prop:Size", &IID_IPropertyStore, &Result),
           E_NOINTERFACE);
    ok_ptr(Result, NULL);

    for (Index = 0; Index < ARRAYSIZE(Cases); Index++)
    {
        IPropertyDescriptionList *List = (void *)0xdeadbeef;
        hr = PSGetPropertyDescriptionListFromString(Cases[Index].Text, &IID_IPropertyDescriptionList,
                                                     (void **)&List);
        ok(hr == Cases[Index].Status, "Case %u returned %#lx, expected %#lx\n",
           Index, hr, Cases[Index].Status);
        if (FAILED(hr))
        {
            ok_ptr(List, NULL);
            continue;
        }

        ok_hex(IPropertyDescriptionList_GetCount(List, &Count), S_OK);
        ok(Count == Cases[Index].Count, "Case %u returned %u properties\n", Index, Count);
        Result = (void *)0xdeadbeef;
        ok_hex(IPropertyDescriptionList_GetAt(List, Count, &IID_IPropertyDescription, &Result),
               TYPE_E_OUTOFBOUNDS);
        ok_ptr(Result, NULL);
        IPropertyDescriptionList_Release(List);
    }
}

static void TestOverrides(void)
{
    static const WCHAR Text[] =
        L"prop:*~(39)System.Title;Missing;+Size;System.Size;System.Title;"
        L"^!#-System.Title;0System.Title;3System.Title;|System.Title;/System.Title";
    IPropertySystem *System = NULL;
    IPropertyDescriptionList *List = NULL;
    IPropertyDescription *Description = NULL;
    void *Result = (void *)0xdeadbeef;
    PWSTR Name = NULL;
    UINT Count;
    HRESULT hr;

    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&System);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = IPropertySystem_GetPropertyDescriptionListFromString(System, Text, &IID_IPropertyDescriptionList,
                                                              (void **)&List);
    IPropertySystem_Release(System);
    ok_hex(hr, INPLACE_S_TRUNCATED);
    if (FAILED(hr))
        return;

    ok_hex(IPropertyDescriptionList_GetCount(List, &Count), S_OK);
    ok_int(Count, 9);
    CheckEntry(List, 0, L"System.Title", PDVF_SHOWONLYIFPRESENT | PDVF_HIDELABEL, 39);
    CheckEntry(List, 1, L"System.Size", PDVF_RIGHTALIGN, 10);
    CheckEntry(List, 2, L"System.Size", PDVF_RIGHTALIGN | PDVF_SORTDESCENDING, 10);
    CheckEntry(List, 3, L"System.Title", 0, 20);
    CheckEntry(List, 4, L"System.Title",
               PDVF_BEGINNEWGROUP | PDVF_CANWRAP | PDVF_FILLAREA | PDVF_SORTDESCENDING, 20);
    CheckEntry(List, 5, L"System.Title",
               PDVF_SHOWBYDEFAULT | PDVF_SHOWINPRIMARYLIST | PDVF_SHOWINSECONDARYLIST, 20);
    CheckEntry(List, 6, L"System.Title", PDVF_HIDDEN, 20);
    CheckEntry(List, 7, L"System.Title", PDVF_CENTERALIGN, 20);
    CheckEntry(List, 8, L"System.Title", PDVF_RIGHTALIGN, 20);

    ok_hex(IPropertyDescriptionList_GetAt(List, 0, &IID_IPropertyStore, &Result), E_NOINTERFACE);
    ok_ptr(Result, NULL);
    hr = IPropertyDescriptionList_GetAt(List, 0, &IID_IPropertyDescription, (void **)&Description);
    IPropertyDescriptionList_Release(List);
    ok_hex(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        ok_hex(IPropertyDescription_GetCanonicalName(Description, &Name), S_OK);
        ok_wstr(Name, L"System.Title");
        CoTaskMemFree(Name);
        IPropertyDescription_Release(Description);
    }
}

START_TEST(proplist)
{
    HRESULT hr = CoInitialize(NULL);
    if (SUCCEEDED(hr))
    {
        TestParsing();
        TestOverrides();
        CoUninitialize();
    }
    else
        ok_hex(hr, S_OK);
}

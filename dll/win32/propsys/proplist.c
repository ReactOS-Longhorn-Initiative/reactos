/*
 * PROJECT:     ReactOS Property System
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Property description lists for shell views
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#ifdef __REACTOS__

typedef struct
{
    IPropertyDescriptionList Interface;
    LONG References;
    UINT Count;
    IPropertyDescription *Items[ANYSIZE_ARRAY];
} DESCRIPTION_LIST;

static
DESCRIPTION_LIST *
ListFromInterface(
    _In_ IPropertyDescriptionList *Interface)
{
    return CONTAINING_RECORD(Interface, DESCRIPTION_LIST, Interface);
}

static
HRESULT
STDMETHODCALLTYPE
List_QueryInterface(
    _In_ IPropertyDescriptionList *Interface,
    _In_ REFIID Id,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!IsEqualIID(Id, &IID_IUnknown) && !IsEqualIID(Id, &IID_IPropertyDescriptionList))
        return E_NOINTERFACE;

    IPropertyDescriptionList_AddRef(Interface);
    *Result = Interface;
    return S_OK;
}

static
ULONG
STDMETHODCALLTYPE
List_AddRef(
    _In_ IPropertyDescriptionList *Interface)
{
    return InterlockedIncrement(&ListFromInterface(Interface)->References);
}

static
ULONG
STDMETHODCALLTYPE
List_Release(
    _In_ IPropertyDescriptionList *Interface)
{
    DESCRIPTION_LIST *List = ListFromInterface(Interface);
    ULONG References = InterlockedDecrement(&List->References);
    UINT Index;

    if (!References)
    {
        for (Index = 0; Index < List->Count; Index++)
            IPropertyDescription_Release(List->Items[Index]);
        CoTaskMemFree(List);
    }
    return References;
}

static
HRESULT
STDMETHODCALLTYPE
List_GetCount(
    _In_ IPropertyDescriptionList *Interface,
    _Out_ UINT *Count)
{
    if (!Count)
        return E_POINTER;
    *Count = ListFromInterface(Interface)->Count;
    return S_OK;
}

static
HRESULT
STDMETHODCALLTYPE
List_GetAt(
    _In_ IPropertyDescriptionList *Interface,
    _In_ UINT Index,
    _In_ REFIID Id,
    _COM_Outptr_ void **Result)
{
    DESCRIPTION_LIST *List = ListFromInterface(Interface);

    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (Index >= List->Count)
        return TYPE_E_OUTOFBOUNDS;
    if (!Id)
        return E_INVALIDARG;

    return IPropertyDescription_QueryInterface(List->Items[Index], Id, Result);
}

static const IPropertyDescriptionListVtbl ListVtbl =
{
    List_QueryInterface,
    List_AddRef,
    List_Release,
    List_GetCount,
    List_GetAt
};

static
HRESULT
AddProperty(
    _Inout_ DESCRIPTION_LIST *List,
    _In_ PCWSTR Name)
{
    static const struct
    {
        WCHAR Prefix;
        PROPDESC_VIEW_FLAGS Flags;
    } Modifiers[] =
    {
        { L'*', PDVF_SHOWONLYIFPRESENT },
        { L'~', PDVF_HIDELABEL },
        { L'^', PDVF_BEGINNEWGROUP },
        { L'!', PDVF_CANWRAP },
        { L'#', PDVF_FILLAREA },
        { L'|', PDVF_CENTERALIGN },
        { L'/', PDVF_RIGHTALIGN },
        { L'-', PDVF_SORTDESCENDING },
        { L'0', PDVF_SHOWBYDEFAULT | PDVF_SHOWINPRIMARYLIST | PDVF_SHOWINSECONDARYLIST },
        { L'1', PDVF_SHOWINPRIMARYLIST | PDVF_SHOWINSECONDARYLIST },
        { L'2', PDVF_SHOWINSECONDARYLIST },
        { L'3', PDVF_HIDDEN }
    };
    PROPDESC_VIEW_FLAGS SetFlags = 0, ClearFlags = 0;
    UINT Index, Width = 0;
    HRESULT hr;

    while (*Name)
    {
        if (*Name == L'(')
        {
            PWSTR End;
            Width = wcstoul(Name + 1, &End, 10);
            if (*End != L')')
                return S_FALSE;
            Name = End + 1;
            continue;
        }
        if (*Name == L'+')
        {
            ClearFlags |= PDVF_SORTDESCENDING;
            Name++;
            continue;
        }

        for (Index = 0; Index < ARRAYSIZE(Modifiers); Index++)
        {
            if (Modifiers[Index].Prefix == *Name)
                break;
        }
        if (Index == ARRAYSIZE(Modifiers))
            break;

        SetFlags |= Modifiers[Index].Flags;
        Name++;
    }

    if (!*Name)
        return S_OK;
    hr = PropertyDescription_Create(Name, SetFlags, ClearFlags, Width, &List->Items[List->Count]);
    if (SUCCEEDED(hr))
        List->Count++;
    return hr;
}

HRESULT
WINAPI
PSGetPropertyDescriptionListFromString(
    _In_ PCWSTR Text,
    _In_ REFIID Id,
    _COM_Outptr_ void **Result)
{
    DESCRIPTION_LIST *List;
    PCWSTR Cursor;
    PWSTR Buffer, Item, Next;
    SIZE_T Separators = 0, Length;
    HRESULT hr, Status = S_OK;

    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!Text || !Id)
        return E_INVALIDARG;
    if (_wcsnicmp(Text, L"prop:", 5))
        return E_FAIL;

    Text += 5;
    for (Cursor = Text; *Cursor; Cursor++)
    {
        if (*Cursor == L';')
            Separators++;
    }
    Length = Cursor - Text + 1;
    if (Separators >= UINT_MAX || Separators > (SIZE_MAX - sizeof(*List)) / sizeof(List->Items[0]) ||
        Length > SIZE_MAX / sizeof(*Buffer))
    {
        return E_OUTOFMEMORY;
    }

    List = CoTaskMemAlloc(sizeof(*List) + Separators * sizeof(List->Items[0]));
    if (!List)
        return E_OUTOFMEMORY;

    List->Interface.lpVtbl = &ListVtbl;
    List->References = 1;
    List->Count = 0;
    Buffer = CoTaskMemAlloc(Length * sizeof(*Buffer));
    if (!Buffer)
    {
        List_Release(&List->Interface);
        return E_OUTOFMEMORY;
    }

    CopyMemory(Buffer, Text, Length * sizeof(*Buffer));
    for (Item = Buffer; Item; Item = Next)
    {
        Next = wcschr(Item, L';');
        if (Next)
            *Next++ = UNICODE_NULL;

        hr = AddProperty(List, Item);
        if (hr == S_FALSE)
            break;
        if (hr == TYPE_E_ELEMENTNOTFOUND || hr == E_INVALIDARG)
            Status = INPLACE_S_TRUNCATED;
        else if (FAILED(hr))
        {
            Status = hr;
            break;
        }
    }
    CoTaskMemFree(Buffer);

    if (SUCCEEDED(Status))
    {
        hr = List_QueryInterface(&List->Interface, Id, Result);
        if (FAILED(hr))
            Status = hr;
    }
    List_Release(&List->Interface);
    return Status;
}

#endif

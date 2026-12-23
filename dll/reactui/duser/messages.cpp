/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Registered gadget message and property identifiers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <stdlib.h>
#include <string.h>

/* Registered ids grow from here and are never reused */
#define ROSUI_FIRST_MESSAGE_ID      0xFC240
#define ROSUI_FIRST_PROPERTY_ID     1

namespace
{

/** @brief One registration, keyed by GUID or by name, released when RefCount drops to 0. */
struct RegisteredId
{
    GUID Id;
    LPWSTR Name;
    int RefCount;
    int Value;
};

struct IdTable
{
    std::vector<RegisteredId> Entries;
    int NextValue;
};

} // namespace

static SRWLOCK s_IdLock = SRWLOCK_INIT;
static IdTable s_Messages = { std::vector<RegisteredId>(), ROSUI_FIRST_MESSAGE_ID };
static IdTable s_Properties = { std::vector<RegisteredId>(), ROSUI_FIRST_PROPERTY_ID };

/* Properties animated by the built-in flows */
static const GUID s_AlphaPropertyId =
    { 0x1b4f5b1c, 0x10e7, 0x430e, { 0xa6, 0xe6, 0x90, 0x18, 0x87, 0xca, 0x21, 0xe7 } };
static const GUID s_RectPropertyId =
    { 0x0fc13bde, 0x0f4d, 0x4906, { 0xa5, 0xba, 0xae, 0x90, 0x01, 0x8b, 0xf7, 0x0b } };
static const GUID s_RotatePropertyId =
    { 0xb71a214d, 0x97e2, 0x453d, { 0xa2, 0x6b, 0x65, 0xf5, 0xbc, 0x73, 0x3b, 0x29 } };
static const GUID s_ScalePropertyId =
    { 0x2b085db8, 0xe13a, 0x452f, { 0xbd, 0x66, 0x76, 0x76, 0x4b, 0x3a, 0xf5, 0x43 } };

static PRID s_AlphaProperty = 0;
static PRID s_RectProperty = 0;
static PRID s_RotateProperty = 0;
static PRID s_ScaleProperty = 0;

static
std::vector<RegisteredId>::iterator
FindEntry(
    _In_ IdTable* Table,
    _In_opt_ const GUID* Id,
    _In_opt_z_ LPCWSTR Name)
{
    auto Entry = Table->Entries.begin();

    for (; Entry != Table->Entries.end(); ++Entry)
    {
        if (Id && !Entry->Name && !memcmp(&Entry->Id, Id, sizeof(*Id)))
            break;

        /* Names compare like RegisterWindowMessage does */
        if (Name && Entry->Name && !_wcsicmp(Entry->Name, Name))
            break;
    }

    return Entry;
}

static
HRESULT
AddRefId(
    _In_ IdTable* Table,
    _In_opt_ const GUID* Id,
    _In_opt_z_ LPCWSTR Name,
    _Out_ int* Value)
{
    RegisteredId NewEntry = {};
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive(&s_IdLock);

    auto Entry = FindEntry(Table, Id, Name);
    if (Entry != Table->Entries.end())
    {
        Entry->RefCount++;
        *Value = Entry->Value;
        goto Cleanup;
    }

    if (Id)
        NewEntry.Id = *Id;

    if (Name)
    {
        NewEntry.Name = _wcsdup(Name);
        if (!NewEntry.Name)
        {
            *Value = 0;
            hr = E_OUTOFMEMORY;
            goto Cleanup;
        }
    }

    NewEntry.RefCount = 1;
    NewEntry.Value = Table->NextValue++;
    Table->Entries.push_back(NewEntry);
    *Value = NewEntry.Value;

Cleanup:
    ReleaseSRWLockExclusive(&s_IdLock);
    return hr;
}

static
HRESULT
ReleaseId(
    _In_ IdTable* Table,
    _In_opt_ const GUID* Id,
    _In_opt_z_ LPCWSTR Name)
{
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive(&s_IdLock);

    auto Entry = FindEntry(Table, Id, Name);
    if (Entry == Table->Entries.end())
    {
        hr = E_INVALIDARG;
        goto Cleanup;
    }

    if (--Entry->RefCount == 0)
    {
        free(Entry->Name);
        Table->Entries.erase(Entry);
    }

Cleanup:
    ReleaseSRWLockExclusive(&s_IdLock);
    return hr;
}

static
int
RegisterId(
    _In_ IdTable* Table,
    _In_opt_ const GUID* Id,
    _In_opt_z_ LPCWSTR Name)
{
    HRESULT hr;
    int Value;

    if (!Id && !Name)
    {
        SetLastError(E_INVALIDARG);
        return 0;
    }

    hr = AddRefId(Table, Id, Name, &Value);
    if (FAILED(hr))
    {
        SetLastError(hr);
        return 0;
    }

    return Value;
}

static
BOOL
UnregisterId(
    _In_ IdTable* Table,
    _In_opt_ const GUID* Id,
    _In_opt_z_ LPCWSTR Name)
{
    HRESULT hr;

    if (!Id && !Name)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    hr = ReleaseId(Table, Id, Name);
    if (FAILED(hr))
    {
        SetLastError(hr);
        return FALSE;
    }

    return TRUE;
}

DUSER_API
MSGID
WINAPI
RegisterGadgetMessage(
    _In_ const GUID* Id)
{
    return RegisterId(&s_Messages, Id, NULL);
}

DUSER_API
MSGID
WINAPI
RegisterGadgetMessageString(
    _In_z_ LPCWSTR Name)
{
    return RegisterId(&s_Messages, NULL, Name);
}

DUSER_API
BOOL
WINAPI
UnregisterGadgetMessage(
    _In_ const GUID* Id)
{
    return UnregisterId(&s_Messages, Id, NULL);
}

DUSER_API
BOOL
WINAPI
UnregisterGadgetMessageString(
    _In_z_ LPCWSTR Name)
{
    return UnregisterId(&s_Messages, NULL, Name);
}

DUSER_API
BOOL
WINAPI
FindGadgetMessages(
    _In_reads_(Count) const GUID** Ids,
    _Out_writes_(Count) MSGID* Messages,
    _In_ int Count)
{
    HRESULT hr = S_OK;
    int i;

    if (!Ids || !Messages)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    AcquireSRWLockShared(&s_IdLock);
    for (i = 0; i < Count; i++)
    {
        auto Entry = FindEntry(&s_Messages, Ids[i], NULL);

        /* Unknown ids come back as 0, the rest are still looked up */
        if (Entry == s_Messages.Entries.end())
        {
            Messages[i] = 0;
            hr = ROSUI_E_MESSAGENOTFOUND;
        }
        else
        {
            Messages[i] = Entry->Value;
        }
    }
    ReleaseSRWLockShared(&s_IdLock);

    if (FAILED(hr))
    {
        SetLastError(hr);
        return FALSE;
    }

    return TRUE;
}

DUSER_API
PRID
WINAPI
RegisterGadgetProperty(
    _In_ const GUID* Id)
{
    return RegisterId(&s_Properties, Id, NULL);
}

DUSER_API
BOOL
WINAPI
UnregisterGadgetProperty(
    _In_ const GUID* Id)
{
    return UnregisterId(&s_Properties, Id, NULL);
}

static
PRID
GetFlowProperty(
    _Inout_ PRID* Property,
    _In_ const GUID* Id)
{
    /* A racing second registration only bumps the refcount of the same id */
    if (!*Property)
        *Property = RegisterGadgetProperty(Id);

    return *Property;
}

DUSER_API
PRID
WINAPI
DUserGetAlphaPRID()
{
    return GetFlowProperty(&s_AlphaProperty, &s_AlphaPropertyId);
}

DUSER_API
PRID
WINAPI
DUserGetRectPRID()
{
    return GetFlowProperty(&s_RectProperty, &s_RectPropertyId);
}

DUSER_API
PRID
WINAPI
DUserGetRotatePRID()
{
    return GetFlowProperty(&s_RotateProperty, &s_RotatePropertyId);
}

DUSER_API
PRID
WINAPI
DUserGetScalePRID()
{
    return GetFlowProperty(&s_ScaleProperty, &s_ScalePropertyId);
}

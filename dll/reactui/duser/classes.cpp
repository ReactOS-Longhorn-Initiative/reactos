/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     DirectUser message class registry
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <stdlib.h>

#define NDEBUG
#include "rosuidebug.h"

/* HRESULT for ERROR_CLASS_ALREADY_EXISTS */
#define ROSUI_E_CLASS_EXISTS        ((HRESULT)0x80070582L)

namespace
{

/** @brief A registered message class, created by whichever of guts, stub or super comes first. */
struct MessageClass
{
    LPWSTR Name;
    MessageClass* Super;
    DUser::MessageClassGuts* Guts;

    /* Super views registered before the guts, filled in once the guts arrive */
    std::vector<DUser::MessageClassSuper*> PendingSupers;
};

} // namespace

static SRWLOCK s_ClassLock = SRWLOCK_INIT;
static std::vector<MessageClass*> s_Classes;

static
MessageClass*
FindClassByName(
    _In_z_ LPCWSTR Name)
{
    for (MessageClass* Class : s_Classes)
    {
        /* Class names are atoms, which compare without case */
        if (!_wcsicmp(Class->Name, Name))
            return Class;
    }

    return NULL;
}

static
MessageClass*
LookupClass(
    _In_opt_ HCLASS Handle)
{
    MessageClass* Result = NULL;

    AcquireSRWLockShared(&s_ClassLock);
    for (MessageClass* Class : s_Classes)
    {
        if ((HCLASS)Class == Handle)
        {
            Result = Class;
            break;
        }
    }
    ReleaseSRWLockShared(&s_ClassLock);

    return Result;
}

/** @brief Finds a class by name or adds an empty one; the caller holds s_ClassLock. */
static
MessageClass*
BuildClass(
    _In_z_ LPCWSTR Name)
{
    MessageClass* Class = FindClassByName(Name);

    if (Class)
        return Class;

    Class = new MessageClass();
    Class->Name = _wcsdup(Name);
    if (!Class->Name)
    {
        delete Class;
        return NULL;
    }

    Class->Super = NULL;
    Class->Guts = NULL;
    s_Classes.push_back(Class);
    return Class;
}

DUSER_API
HCLASS
WINAPI
DUserRegisterGuts(
    _Inout_ DUser::MessageClassGuts* Guts)
{
    MessageClass* Class = NULL;
    MessageClass* Super = NULL;
    HRESULT hr = S_OK;

    if (!Guts || Guts->Size != sizeof(*Guts) || !Guts->ClassName)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    AcquireSRWLockExclusive(&s_ClassLock);

    Class = BuildClass(Guts->ClassName);
    if (Guts->SuperName)
        Super = BuildClass(Guts->SuperName);

    if (!Class || (Guts->SuperName && !Super))
    {
        hr = E_OUTOFMEMORY;
        goto Cleanup;
    }

    if (Class->Guts)
    {
        hr = ROSUI_E_CLASS_EXISTS;
        goto Cleanup;
    }

    Class->Guts = Guts;
    Class->Super = Super;
    Guts->NewClass = (HCLASS)Class;
    Guts->SuperClass = (HCLASS)Super;

    for (DUser::MessageClassSuper* Pending : Class->PendingSupers)
        Pending->MethodTable = Guts->Messages;
    Class->PendingSupers.clear();

Cleanup:
    ReleaseSRWLockExclusive(&s_ClassLock);

    if (FAILED(hr))
    {
        SetLastError(hr);
        return NULL;
    }

    return (HCLASS)Class;
}

DUSER_API
HCLASS
WINAPI
DUserRegisterStub(
    _Inout_ DUser::MessageClassStub* Stub)
{
    MessageClass* Class;

    if (!Stub || Stub->Size != sizeof(*Stub) || !Stub->ClassName)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    AcquireSRWLockExclusive(&s_ClassLock);
    Class = BuildClass(Stub->ClassName);
    ReleaseSRWLockExclusive(&s_ClassLock);

    if (!Class)
    {
        SetLastError(E_OUTOFMEMORY);
        return NULL;
    }

    /* Methods are sent straight to gadget procedures, so stub slots stay unbound */
    if (Stub->MessageCount > 0)
        DPRINT1("Method slots of %S are not bound\n", Stub->ClassName);

    return (HCLASS)Class;
}

DUSER_API
HCLASS
WINAPI
DUserRegisterSuper(
    _Inout_ DUser::MessageClassSuper* Super)
{
    MessageClass* Class;

    if (!Super || Super->Size != sizeof(*Super) || !Super->ClassName)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    AcquireSRWLockExclusive(&s_ClassLock);

    Class = BuildClass(Super->ClassName);
    if (Class)
    {
        if (Class->Guts)
            Super->MethodTable = Class->Guts->Messages;
        else
            Class->PendingSupers.push_back(Super);
    }

    ReleaseSRWLockExclusive(&s_ClassLock);

    if (!Class)
    {
        SetLastError(E_OUTOFMEMORY);
        return NULL;
    }

    return (HCLASS)Class;
}

DUSER_API
HCLASS
WINAPI
DUserFindClass(
    _In_z_ LPCWSTR Name,
    _In_ DWORD Version)
{
    MessageClass* Class;

    if (Version != ROSUI_CLASS_VERSION || !Name)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    AcquireSRWLockShared(&s_ClassLock);
    Class = FindClassByName(Name);
    ReleaseSRWLockShared(&s_ClassLock);

    if (!Class)
        SetLastError(ROSUI_E_CLASSNOTFOUND);

    return (HCLASS)Class;
}

/* DUserBuildGadget never creates class objects, so no object pointer can be one of ours */

DUSER_API
DUser::Gadget*
WINAPI
DUserBuildGadget(
    _In_ HCLASS Class,
    _In_opt_ DUser::Gadget::ConstructInfo* Info)
{
    if (!LookupClass(Class))
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    DPRINT1("Building class objects is not implemented\n");
    SetLastError(E_NOTIMPL);
    return NULL;
}

DUSER_API
BOOL
WINAPI
DUserInstanceOf(
    _In_opt_ DUser::Gadget* Object,
    _In_ HCLASS Class)
{
    SetLastError(E_INVALIDARG);
    return FALSE;
}

DUSER_API
DUser::Gadget*
WINAPI
DUserCastClass(
    _In_opt_ DUser::Gadget* Object,
    _In_ HCLASS Class)
{
    if (!Object)
        return NULL;

    if (!LookupClass(Class))
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    return DUserInstanceOf(Object, Class) ? Object : NULL;
}

DUSER_API
DUser::Gadget*
WINAPI
DUserCastDirect(
    _In_opt_ HGADGET Gadget)
{
    return NULL;
}

DUSER_API
HGADGET
WINAPI
DUserCastHandle(
    _In_opt_ DUser::Gadget* Object)
{
    return NULL;
}

DUSER_API
void*
WINAPI
DUserGetGutsData(
    _In_opt_ DUser::Gadget* Object,
    _In_ HCLASS Class)
{
    SetLastError(E_INVALIDARG);
    return NULL;
}

DUSER_API
HRESULT
WINAPI
DUserDeleteGadget(
    _In_opt_ DUser::Gadget* Object)
{
    return E_INVALIDARG;
}

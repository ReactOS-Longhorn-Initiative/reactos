/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element class registry
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <map>
#include <string>

#define NDEBUG
#include "rosuidebug.h"

/* GLOBALS *******************************************************************/

DirectUI::CClassFactory* GlobalCClassFactory;

namespace DirectUI
{

int GlobalRegisteredClasses = 0;
int GlobalClassIndex = 1;

/* Class names compare without case, as markup spells them freely */
struct ClassNameLess
{
    bool operator()(
        _In_ const std::wstring& Left,
        _In_ const std::wstring& Right) const
    {
        return _wcsicmp(Left.c_str(), Right.c_str()) < 0;
    }
};

typedef std::map<HINSTANCE, IClassInfo*> ModuleClassMap;

/* Process wide classes: one per name, whoever registered it */
static std::map<std::wstring, IClassInfo*, ClassNameLess> GlobalClasses;

/* Module classes: one per name and owning module */
static std::map<std::wstring, ModuleClassMap, ClassNameLess> LocalClasses;

/* InitProcessPriv references held by each module */
static std::map<HINSTANCE, ULONG> ModuleRefs;

/* FUNCTIONS *****************************************************************/

/*
 * A global class wins. Otherwise the caller's own module class is used, and failing that
 * the module class with the lowest module handle, so markup from any module still resolves.
 */
IClassInfo*
WINAPI
CClassFactory::Get(
    _In_ const wchar_t* Name,
    _In_opt_ HINSTANCE Module)
{
    auto Global = GlobalClasses.find(Name);
    if (Global != GlobalClasses.end())
        return Global->second;

    auto Local = LocalClasses.find(Name);
    if (Local == LocalClasses.end())
        return NULL;

    ModuleClassMap& Modules = Local->second;
    auto Owned = Modules.find(Module);
    if (Owned != Modules.end())
        return Owned->second;

    if (Modules.empty())
        return NULL;

    return Modules.begin()->second;
}

IClassInfo*
WINAPI
CClassFactory::GetExact(
    _In_ bool IsGlobal,
    _In_ const wchar_t* Name,
    _In_opt_ HINSTANCE Module)
{
    if (IsGlobal)
    {
        auto Global = GlobalClasses.find(Name);
        return (Global != GlobalClasses.end()) ? Global->second : NULL;
    }

    auto Local = LocalClasses.find(Name);
    if (Local == LocalClasses.end())
        return NULL;

    auto Owned = Local->second.find(Module);
    return (Owned != Local->second.end()) ? Owned->second : NULL;
}

HRESULT
WINAPI
CClassFactory::GetNextClassId()
{
    return GlobalClassIndex++;
}

HRESULT
WINAPI
CClassFactory::Initialize()
{
    GlobalClasses.clear();
    LocalClasses.clear();
    ModuleRefs.clear();
    return S_OK;
}

HRESULT
WINAPI
CClassFactory::ModuleAddRef(
    _In_opt_ HINSTANCE Module)
{
    ModuleRefs[Module]++;
    return S_OK;
}

/* The last reference of a module drops every class it registered, global or not */
HRESULT
WINAPI
CClassFactory::ModuleRelease(
    _In_opt_ HINSTANCE Module)
{
    auto Ref = ModuleRefs.find(Module);
    if (Ref == ModuleRefs.end())
        return E_INVALIDARG;

    if (--Ref->second)
        return S_OK;

    ModuleRefs.erase(Ref);

    for (auto Global = GlobalClasses.begin(); Global != GlobalClasses.end();)
    {
        auto Current = Global++;

        if (Current->second->GetModule() == Module)
            GlobalClasses.erase(Current);
    }

    for (auto Local = LocalClasses.begin(); Local != LocalClasses.end();)
    {
        auto Current = Local++;

        Current->second.erase(Module);
        if (Current->second.empty())
            LocalClasses.erase(Current);
    }

    return S_OK;
}

HRESULT
WINAPI
CClassFactory::Register(
    _In_opt_ IClassInfo* ClassInfo)
{
    if (!ClassInfo)
    {
        DPRINT1("Called with a NULL class\n");
        return E_INVALIDARG;
    }

    const wchar_t* Name = ClassInfo->GetName();

    if (ClassInfo->IsGlobal())
    {
        GlobalClasses[Name] = ClassInfo;
    }
    else
    {
        LocalClasses[Name][ClassInfo->GetModule()] = ClassInfo;
    }

    DPRINT("Registering %ws\n", Name);

    GlobalRegisteredClasses++;
    return S_OK;
}

HRESULT
WINAPI
CClassFactory::Create(
    _Outptr_result_maybenull_ CClassFactory** Factory)
{
    *Factory = NULL;

    CClassFactory* NewFactory = new CClassFactory();
    HRESULT hr = NewFactory->Initialize();
    if (FAILED(hr))
    {
        delete NewFactory;
        return hr;
    }

    *Factory = NewFactory;
    return hr;
}

} // namespace DirectUI

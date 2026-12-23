/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Common element class information
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

/* Global index of a class that has not been registered yet */
#define ROSUI_CLASS_INDEX_UNREGISTERED UINT_MAX

/*
 * ClassInfoBase itself is only {vptr, m_Impl}: apps allocate ClassInfo objects in
 * their own modules with that layout, so all state lives here.
 */
struct ClassInfoBaseImpl
{
    const PropertyInfo* const* m_Properties;
    unsigned int m_PropertyCount;
    DWORD m_GlobalIndex;
    const wchar_t* m_Name;
    HINSTANCE m_Module;
    BOOL m_IsGlobal;
    DWORD m_RefCount;
    DWORD m_ChildCount;
    DWORD m_BasePropertyCount;
};

ClassInfoBase::ClassInfoBase(
    _In_ const ClassInfoBase& Other)
{
    m_Impl = new ClassInfoBaseImpl();
    if (Other.m_Impl)
        *m_Impl = *Other.m_Impl;
}

ClassInfoBase::ClassInfoBase()
{
    m_Impl = new ClassInfoBaseImpl();
}

ClassInfoBase::~ClassInfoBase()
{
    if (!m_Impl)
        return;

    if (m_Impl->m_Name)
        free((void*)m_Impl->m_Name);

    delete m_Impl;
    m_Impl = NULL;
}

ClassInfoBase&
ClassInfoBase::operator=(
    _In_ const ClassInfoBase& Other)
{
    return *this;
}

void
ClassInfoBase::AddRef()
{
    m_Impl->m_RefCount++;
}

int
ClassInfoBase::Release()
{
    return --m_Impl->m_RefCount;
}

const PropertyInfo*
ClassInfoBase::EnumPropertyInfo(
    _In_ unsigned int Index)
{
    if (Index < m_Impl->m_PropertyCount)
    {
        /* A class may be registered with a count but no table */
        if (!m_Impl->m_Properties)
            return NULL;

        return m_Impl->m_Properties[Index];
    }

    IClassInfo* BaseClass = GetBaseClass();
    if (!BaseClass)
        return NULL;

    return BaseClass->EnumPropertyInfo(Index - m_Impl->m_PropertyCount);
}

const PropertyInfo*
ClassInfoBase::GetByClassIndex(
    _In_ unsigned int Index)
{
    if (Index < m_Impl->m_BasePropertyCount)
        return m_Impl->m_Properties[Index];

    return GetBaseClass()->EnumPropertyInfo(Index - m_Impl->m_BasePropertyCount);
}

unsigned int
ClassInfoBase::GetPICount() const
{
    return m_Impl->m_PropertyCount;
}

unsigned int
ClassInfoBase::GetGlobalIndex() const
{
    return m_Impl->m_GlobalIndex;
}

const wchar_t*
ClassInfoBase::GetName() const
{
    return m_Impl->m_Name;
}

bool
ClassInfoBase::IsValidProperty(
    _In_ const PropertyInfo* Property) const
{
    if (Property->Data && Property->Data->Owner == this)
        return true;

    return GetBaseClass()->IsValidProperty(Property);
}

bool
ClassInfoBase::IsSubclassOf(
    _In_ IClassInfo* BaseClass) const
{
    if (static_cast<const IClassInfo*>(this) == BaseClass)
        return true;

    IClassInfo* Parent = GetBaseClass();
    return Parent && Parent->IsSubclassOf(BaseClass);
}

void
ClassInfoBase::Destroy()
{
    delete this;
}

HINSTANCE
ClassInfoBase::GetModule() const
{
    return m_Impl->m_Module;
}

bool
ClassInfoBase::IsGlobal() const
{
    return m_Impl->m_IsGlobal;
}

void
ClassInfoBase::AddChild()
{
    m_Impl->m_ChildCount++;
}

void
ClassInfoBase::RemoveChild()
{
    m_Impl->m_ChildCount--;
}

int
ClassInfoBase::GetChildren() const
{
    return m_Impl->m_ChildCount;
}

void
ClassInfoBase::AssertPIZeroRef() const
{
}

bool
WINAPI
ClassInfoBase::ClassExist(
    _Outptr_ IClassInfo** Result,
    _In_reads_opt_(PropertyCount) const PropertyInfo* const* Properties,
    _In_ unsigned int PropertyCount,
    _In_opt_ IClassInfo* BaseClass,
    _In_opt_ HINSTANCE Module,
    _In_ const wchar_t* Name,
    _In_ bool IsGlobal)
{
    if (!GlobalCClassFactory)
        return false;

    IClassInfo* ClassInfo = GlobalCClassFactory->GetExact(IsGlobal, Name, Module);
    if (!ClassInfo)
        return false;

    ClassInfo->AddRef();
    *Result = ClassInfo;
    return true;
}

long
ClassInfoBase::Initialize(
    _In_opt_ HINSTANCE Module,
    _In_ const wchar_t* Name,
    _In_ bool IsGlobal,
    _In_reads_opt_(PropertyCount) const PropertyInfo* const* Properties,
    _In_ unsigned int PropertyCount)
{
    m_Impl->m_Properties = Properties;
    m_Impl->m_PropertyCount = PropertyCount;
    m_Impl->m_Module = Module;
    m_Impl->m_IsGlobal = IsGlobal;

    IClassInfo* BaseClass = GetBaseClass();
    m_Impl->m_BasePropertyCount = BaseClass ? BaseClass->GetPICount() : 0;
    m_Impl->m_GlobalIndex = ROSUI_CLASS_INDEX_UNREGISTERED;
    m_Impl->m_Name = _wcsdup(Name);

    if (!Properties)
        return S_OK;

    for (unsigned int i = 0; i < PropertyCount; i++)
    {
        const PropertyInfo* Property = Properties[i];

        /* Apps declare PropertyInfo const, so registration state goes into Data */
        PropertyInfoData* Data = Property->Data;
        if (!Data)
        {
            DPRINT1("Property %ws has no PropertyInfoData\n", Property->Name);
            continue;
        }

        if (Data->DefaultValue)
        {
            Data->DefaultValue->Release();
            Data->DefaultValue = NULL;
        }

        if (Property->GetDefaultValue)
            Data->DefaultValue = Property->GetDefaultValue();

        Data->Owner = this;
        Data->Index = (int)i;

        if (!Data->DefaultValue)
            DPRINT1("Property %ws has no default value\n", Property->Name);
    }

    return S_OK;
}

long
ClassInfoBase::Register()
{
    if (!GlobalCClassFactory)
        return E_FAIL;

    HRESULT hr = GlobalCClassFactory->Register(this);
    if (SUCCEEDED(hr))
        m_Impl->m_GlobalIndex = (DWORD)GlobalCClassFactory->GetNextClassId();

    return hr;
}

} // namespace DirectUI

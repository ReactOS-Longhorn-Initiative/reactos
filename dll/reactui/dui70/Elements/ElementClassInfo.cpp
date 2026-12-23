/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Class information object for the base Element class
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "ElementClassInfo.h"

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

HRESULT
ElementClassInfo::Register(
    _In_reads_opt_(PropertyCount) const PropertyInfo** Properties,
    _In_ unsigned int PropertyCount)
{
    CritSecLock Lock(Element::GetFactoryLock());

    if (!GlobalCClassFactory)
        return E_FAIL;

    IClassInfo* ClassInfo = NULL;
    HRESULT hr = ElementClassInfo::Create(Properties, PropertyCount, &ClassInfo);
    if (FAILED(hr))
        return hr;

    if (SUCCEEDED(GlobalCClassFactory->Register(ClassInfo)))
        Element::s_pClassInfo = ClassInfo;
    else
        ClassInfo->RemoveChild();

    return hr;
}

HRESULT
ElementClassInfo::Create(
    _In_reads_opt_(PropertyCount) const PropertyInfo** Properties,
    _In_ unsigned int PropertyCount,
    _Outptr_ IClassInfo** Result)
{
    *Result = NULL;

    ElementClassInfo* ClassInfo = new ElementClassInfo();
    if (!ClassInfo)
        return E_OUTOFMEMORY;

    ClassInfo->m_PropertyInfo = Properties;
    ClassInfo->m_PropertyCount = PropertyCount;
    ClassInfo->m_RefCount = 1;
    ClassInfo->m_ChildrenCount = 0;

    if (Properties)
    {
        for (unsigned int i = 0; i < PropertyCount; i++)
        {
            const PropertyInfo* Property = Properties[i];
            if (!Property)
                continue;

            // Registration state goes in the side table; the PropertyInfo may live in .rdata
            PropertyInfoData* Data = Property->Data;
            if (!Data)
            {
                DPRINT1("property %ws has no PropertyInfoData\n", Property->Name);
                continue;
            }

            if (Data->DefaultValue)
            {
                Data->DefaultValue->Release();
                Data->DefaultValue = NULL;
            }

            if (Property->GetDefaultValue)
                Data->DefaultValue = Property->GetDefaultValue();

            Data->Owner = ClassInfo;
            Data->Index = (int)i;

            if (!Data->DefaultValue)
                DPRINT1("default value should not be null for property %ws\n", Property->Name);
        }
    }

    *Result = ClassInfo;
    return S_OK;
}

HRESULT
ElementClassInfo::CreateInstance(
    _In_opt_ Element* Parent,
    _Inout_opt_ ULONG* DeferCookie,
    _Outptr_ Element** Result)
{
    Element* NewElement = HNewAndZero<Element>();

    if (!NewElement)
        return E_OUTOFMEMORY;

    HRESULT hr = NewElement->Initialize(0, Parent, DeferCookie);
    if (FAILED(hr))
    {
        NewElement->Destroy(false);
        return hr;
    }

    *Result = NewElement;
    return hr;
}

void
ElementClassInfo::Destroy()
{
    delete this;
}

void
ElementClassInfo::AddRef()
{
    m_RefCount++;
}

int
ElementClassInfo::Release()
{
    return --m_RefCount;
}

const PropertyInfo*
ElementClassInfo::GetByClassIndex(
    _In_ UINT Index)
{
    if (Index >= m_PropertyCount)
        return NULL;

    return m_PropertyInfo[Index];
}

const PropertyInfo*
ElementClassInfo::EnumPropertyInfo(
    _In_ UINT Index)
{
    if (Index >= m_PropertyCount)
        return NULL;

    return m_PropertyInfo[Index];
}

void
ElementClassInfo::AddChild()
{
    m_ChildrenCount++;
}

void
ElementClassInfo::RemoveChild()
{
    m_ChildrenCount--;
}

} // namespace DirectUI

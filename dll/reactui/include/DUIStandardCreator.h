/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Class info templates used to register element classes
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* Creator for classes that expose a static Create */
template<typename Name>
class StandardCreator
{
public:
    inline static HRESULT CreateInstance(_In_opt_ Element* Parent,
                                         _Inout_opt_ unsigned long* DeferCookie,
                                         _Outptr_ Element** Result)
    {
        return Name::Create(Parent, DeferCookie, Result);
    }
};

/* Creator for classes that cannot be instantiated from markup */
template<typename Name>
class EmptyCreator
{
public:
    inline static HRESULT CreateInstance(_In_opt_ Element* Parent,
                                         _Inout_opt_ unsigned long* DeferCookie,
                                         _Outptr_ Element** Result)
    {
        return E_NOTIMPL;
    }
};

/*
 * Class info of an element class registered by another module. NewClass keeps the
 * registration in its static Class member; BaseClass is reached through its exported
 * GetClassInfoPtr and Register.
 */
template<typename NewClass, typename BaseClass, typename Creator>
class ClassInfo : public ClassInfoBase
{
public:
    virtual HRESULT CreateInstance(_In_opt_ Element* Parent,
                                   _Inout_opt_ unsigned long* DeferCookie,
                                   _Outptr_ Element** Result)
    {
        return Creator::CreateInstance(Parent, DeferCookie, Result);
    }

    virtual IClassInfo* GetBaseClass() const
    {
        return BaseClass::GetClassInfoPtr();
    }

    virtual void Destroy()
    {
        HDelete(this);
        NewClass::Class = NULL;
    }

    static
    HRESULT
    WINAPI
    Create(
        _In_opt_ HINSTANCE Module,
        _In_z_ const wchar_t* Name,
        _In_ bool IsGlobal,
        _In_reads_opt_(PropertyCount) const PropertyInfo* const* Properties,
        _In_ unsigned int PropertyCount,
        _Outptr_ ClassInfo** Result)
    {
        ClassInfo* NewInfo;
        HRESULT hr;

        *Result = NULL;

        NewInfo = HNew<ClassInfo>();
        if (!NewInfo)
            return E_OUTOFMEMORY;

        hr = NewInfo->Initialize(Module, Name, IsGlobal, Properties, PropertyCount);
        if (FAILED(hr))
        {
            HDelete(NewInfo);
            return hr;
        }

        *Result = NewInfo;
        return S_OK;
    }

    static
    HRESULT
    WINAPI
    Register(
        _In_opt_ HINSTANCE Module,
        _In_z_ const wchar_t* Name,
        _In_reads_opt_(PropertyCount) const PropertyInfo* const* Properties,
        _In_ unsigned int PropertyCount,
        _In_ bool IsGlobal)
    {
        IClassInfo* Existing;
        ClassInfo* NewInfo;
        HRESULT hr = S_OK;

        /* The base class is registered first, or gains a reference if it already is */
        if (BaseClass::GetClassInfoPtr())
            BaseClass::GetClassInfoPtr()->AddRef();
        else
            hr = BaseClass::Register();

        if (FAILED(hr))
            return hr;

        CritSecLock Lock(Element::GetFactoryLock());

        /* A matching registration is reused instead of creating a second one */
        if (ClassInfoBase::ClassExist(&Existing, Properties, PropertyCount,
                                      BaseClass::GetClassInfoPtr(), Module, Name, IsGlobal))
        {
            NewClass::Class = Existing;
            return S_OK;
        }

        NewClass::Class = NULL;
        hr = Create(Module, Name, IsGlobal, Properties, PropertyCount, &NewInfo);
        if (FAILED(hr))
            return hr;

        hr = NewInfo->ClassInfoBase::Register();
        if (FAILED(hr))
            NewInfo->Destroy();
        else
            NewClass::Class = NewInfo;

        return hr;
    }
};

/* Allocates T, then runs Initialize(Parent, DeferCookie); T is destroyed again on failure */
template <class T>
HRESULT
WINAPI
CreateAndInit(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    T* NewElement;
    HRESULT hr;

    *Result = NULL;

    NewElement = HNewAndZero<T>();
    if (!NewElement)
        return E_OUTOFMEMORY;

    hr = NewElement->Initialize(Parent, DeferCookie);
    if (FAILED(hr))
        NewElement->Destroy(false);
    else
        *Result = NewElement;

    return hr;
}

/* Same, for classes whose Initialize takes one leading argument (usually creation flags) */
template <class T, class A>
HRESULT
WINAPI
CreateAndInit(
    _In_ A Argument,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    T* NewElement;
    HRESULT hr;

    *Result = NULL;

    NewElement = HNewAndZero<T>();
    if (!NewElement)
        return E_OUTOFMEMORY;

    hr = NewElement->Initialize(Argument, Parent, DeferCookie);
    if (FAILED(hr))
        NewElement->Destroy(false);
    else
        *Result = NewElement;

    return hr;
}

} // namespace DirectUI

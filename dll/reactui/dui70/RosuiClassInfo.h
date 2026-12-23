/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Class info template for the element classes dui70 registers itself
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/*
 * dui70's own classes keep their registration behind SetClassInfoPtr, while the public
 * ClassInfo template writes NewClass::Class the way other modules expect.
 */
template<typename NewClass, typename BaseClass, typename Creator>
class RosuiClassInfo : public ClassInfoBase
{
public:
    HRESULT CreateInstance(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                           _Outptr_ Element** Result) override
    {
        return Creator::CreateInstance(Parent, DeferCookie, Result);
    }

    IClassInfo* GetBaseClass() const override
    {
        return BaseClass::GetClassInfoPtr();
    }

    HRESULT DoRegister()
    {
        return ClassInfoBase::Register();
    }

    void Destroy() override
    {
        delete this;
        NewClass::SetClassInfoPtr(NULL);
    }

    static HRESULT Create(_In_opt_ HINSTANCE Module, _In_ const wchar_t* Name,
                          _In_ unsigned int PropertyCount, _In_ bool IsGlobal,
                          _In_reads_opt_(PropertyCount) const DirectUI::PropertyInfo** Properties,
                          _Outptr_ RosuiClassInfo** Result)
    {
        RosuiClassInfo* NewInfo = new RosuiClassInfo();

        HRESULT hr = NewInfo->Initialize(Module, Name, IsGlobal, Properties, PropertyCount);
        if (SUCCEEDED(hr))
            *Result = NewInfo;

        return hr;
    }

    static HRESULT Register(_In_opt_ HINSTANCE Module, _In_ const wchar_t* Name,
                            _In_reads_opt_(PropertyCount) const DirectUI::PropertyInfo** Properties,
                            _In_ unsigned int PropertyCount, _In_ bool IsGlobal)
    {
        HRESULT hr = S_OK;

        /* The base class is registered first, or gains a reference if it already is */
        if (BaseClass::GetClassInfoPtr() == NULL)
            hr = BaseClass::Register();
        else
            BaseClass::GetClassInfoPtr()->AddRef();

        if (FAILED(hr))
            return hr;

        CritSecLock Lock(Element::GetFactoryLock());

        IClassInfo* BaseInfo = BaseClass::GetClassInfoPtr();
        IClassInfo* ExistingInfo = NewClass::GetClassInfoPtr();

        /* A matching registration is reused instead of creating a second one */
        if (DirectUI::ClassInfoBase::ClassExist(&BaseInfo, Properties, PropertyCount, ExistingInfo,
                                                Module, Name, IsGlobal))
        {
            NewClass::SetClassInfoPtr(BaseInfo);
            return hr;
        }

        RosuiClassInfo* NewInfo = NULL;
        hr = Create(Module, Name, PropertyCount, IsGlobal, Properties, &NewInfo);
        if (FAILED(hr))
            return hr;

        hr = NewInfo->DoRegister();
        if (SUCCEEDED(hr))
            NewClass::SetClassInfoPtr(NewInfo);
        else
            NewInfo->Destroy();

        return hr;
    }
};

} // namespace DirectUI

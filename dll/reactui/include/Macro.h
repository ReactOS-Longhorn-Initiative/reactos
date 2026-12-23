/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that expands a template from the parser
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Macro : public Element
{
public:
    Macro(_In_ const Macro& Other);
    Macro();
    virtual ~Macro();
    Macro& operator=(_In_ const Macro& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static const PropertyInfo* WINAPI ExpandProp();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    void SetDataEntry(_In_opt_ IDataEntry* DataEntry, _In_opt_ Element* BindingsElement);
    HRESULT SetExpand(_In_z_ LPCWSTR Expand);
    void SetParser(_In_opt_ DUIXmlParser* Parser);
    IDataEntry* GetDataEntry();
    LPCWSTR GetExpand(_Outptr_ Value** ValueOut);
    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    virtual HRESULT Add(_In_reads_(Count) Element** Elements, _In_ UINT Count);
    virtual IClassInfo* GetClassInfoW();
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                   _In_ Value* OldValue, _In_ Value* NewValue);

protected:
    virtual HRESULT BuildElement();
    void ResolveBindings();

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

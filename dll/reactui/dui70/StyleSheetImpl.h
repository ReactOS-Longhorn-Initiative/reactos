/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Style sheet rule storage and matching
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <string>
#include <vector>

namespace DirectUI
{

/* One rule condition, e.g. class="WizardPageTitle" or keyfocused="true" from an <if> */
struct SheetCond
{
    int m_ConditionType;
    std::wstring m_Name;
    std::wstring m_Value;
};

/* One property assignment within a rule */
struct SheetDecl
{
    const PropertyInfo* m_Property;
    Value* m_Value;
};

/* Applies m_Declarations to elements of m_ElementType that meet every condition */
struct SheetRule
{
    IClassInfo* m_ElementType;
    std::vector<SheetCond> m_Conditions;
    std::vector<SheetDecl> m_Declarations;
};

class StyleSheetImpl final : public StyleSheet
{
public:
    virtual void Destroy();
    virtual HRESULT AddRule(_In_opt_ const wchar_t** ResourceId, _In_opt_ IClassInfo* ElementType,
                            _In_opt_ Cond** Conditions, _In_opt_ Decl** Declarations);
    virtual void MakeImmutable();
    virtual Value* GetSheetValue(_In_ Element* Target, _In_ const PropertyInfo* Property,
                                 _Inout_opt_ DepRecs* Dependencies, _Inout_opt_ DeferCycle* Cycle,
                                 _Out_opt_ long* Status);
    virtual void GetSheetDependencies(_In_ Element* Target, _In_ const PropertyInfo* Property,
                                      _Inout_opt_ DepRecs* Dependencies,
                                      _Inout_opt_ DeferCycle* Cycle, _Out_opt_ long* Status);
    virtual void GetSheetScope(_In_ Element* Target, _Inout_opt_ DepRecs* Dependencies,
                               _Inout_opt_ DeferCycle* Cycle, _Out_opt_ long* Status);
    virtual const wchar_t* GetSheetResid();
    virtual HRESULT SetSheetResid(_In_ const wchar_t* ResourceId);

    HRESULT Initialize();

    /* Rule API used by the parser in place of AddRule */
    void AddStyleRule(_In_opt_ IClassInfo* ElementType,
                      _In_ const std::vector<SheetCond>& Conditions,
                      _In_ const std::vector<SheetDecl>& Declarations);

private:
    bool RuleMatches(_In_ SheetRule* Rule, _In_ Element* Target);

    const wchar_t* m_ResourceId;
    BOOL m_IsImmutable;
    std::vector<SheetRule*> m_Rules;
};

} // namespace DirectUI

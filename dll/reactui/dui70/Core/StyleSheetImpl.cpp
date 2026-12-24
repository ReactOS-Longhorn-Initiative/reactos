/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Style sheet rule storage and matching
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include "StyleSheetImpl.h"

namespace DirectUI
{

typedef const PropertyInfo* (WINAPI* ROSUI_PROPERTY_GETTER)();

/* An interaction state usable in a condition; a state may be backed by two properties */
struct ROSUI_STATE_CONDITION
{
    const wchar_t* Name;
    ROSUI_PROPERTY_GETTER Property;
    ROSUI_PROPERTY_GETTER AltProperty;
    bool DefaultValue;
};

/* Button and TouchButton have separate pressed/captured PropertyInfos, so both are checked */
static const ROSUI_STATE_CONDITION s_StateConditions[] =
{
    { L"mousefocused", Element::MouseFocusedProp, NULL, false },
    { L"mousewithin", Element::MouseWithinProp, NULL, false },
    { L"keyfocused", Element::KeyFocusedProp, NULL, false },
    { L"keywithin", Element::KeyWithinProp, NULL, false },
    { L"selected", Element::SelectedProp, NULL, false },
    { L"pressed", Button::PressedProp, TouchButton::PressedProp, false },
    { L"captured", Button::CapturedProp, TouchButton::CapturedProp, false },
    { L"enabled", Element::EnabledProp, NULL, true },
    { L"windowactive", Element::WindowActiveProp, NULL, false },
};

/* Reading the current element's sheet here would evaluate the same condition again. */
static
bool
GetElementState(
    _In_ Element* Target,
    _In_ const wchar_t* StateName)
{
    for (const ROSUI_STATE_CONDITION& State : s_StateConditions)
    {
        if (_wcsicmp(StateName, State.Name) != 0)
            continue;

        const PropertyInfo* Property = State.Property();
        Value* Current = Target->GetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
        if (Current->GetType() == (int)ValueType::Unset && Target->GetParent() &&
            (Property == Element::EnabledProp() || Property == Element::SelectedProp() ||
             Property == Element::WindowActiveProp()))
        {
            Current->Release();
            Current = Target->GetParent()->GetValue(Property, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
        }

        bool Result = Current->GetType() == (int)ValueType::Bool ? Current->GetBool() : State.DefaultValue;
        Current->Release();
        if (!Result && State.AltProperty)
            Result = RosuiGetLocalBool(Target, State.AltProperty(), State.DefaultValue);
        return Result;
    }

    return false;
}

static bool
IsStateCondition(
    _In_ const wchar_t* Name)
{
    for (const ROSUI_STATE_CONDITION& State : s_StateConditions)
    {
        if (!_wcsicmp(Name, State.Name))
            return true;
    }

    return false;
}

/* A markup value such as atom(Name), true, 12 or an enum name, compared with the element's value */
static bool
ValueMatchesText(
    _In_ const PropertyInfo* Property,
    _In_ Value* Current,
    _In_opt_z_ const wchar_t* Text)
{
    if (!Text)
        return false;

    switch ((ValueType)Current->GetType())
    {
        case ValueType::Atom:
        {
            wchar_t Name[128];
            const wchar_t* Start = Text;
            size_t Length;

            if (!_wcsnicmp(Start, L"atom(", 5))
                Start += 5;
            for (Length = 0; Start[Length] && Start[Length] != L')' && Length + 1 < _countof(Name); Length++)
                Name[Length] = Start[Length];
            Name[Length] = L'\0';

            ATOM Atom = FindAtomW(Name);
            return Atom && Atom == Current->GetAtom();
        }

        case ValueType::Bool:
            return Current->GetBool() == (_wcsicmp(Text, L"true") == 0);

        case ValueType::String:
            return Current->GetString() && !_wcsicmp(Current->GetString(), Text);

        case ValueType::Int:
        {
            if (Property->EnumValueMap)
            {
                for (auto* Entry = Property->EnumValueMap; Entry->Name; Entry++)
                {
                    if (!_wcsicmp(Entry->Name, Text))
                        return Entry->Value == Current->GetInt();
                }
            }

            wchar_t* End;
            long Number = wcstol(Text, &End, 0);
            return End != Text && Number == Current->GetInt();
        }

        default:
            return false;
    }
}

/* Conditions on any other property compare its local value, or its default, with the markup */
static bool
PropertyConditionMet(
    _In_ Element* Target,
    _In_ const wchar_t* Name,
    _In_opt_z_ const wchar_t* Text)
{
    IClassInfo* Class = Target->GetClassInfoW();
    const PropertyInfo* Property = NULL;

    for (UINT i = 0; Class && (Property = Class->EnumPropertyInfo(i)) != NULL; i++)
    {
        if (Property->Name && !_wcsicmp(Property->Name, Name))
            break;
    }

    if (!Property)
        return false;

    Value* Current = Target->GetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    if (Current->GetType() == (int)ValueType::Unset)
    {
        Current->Release();
        Current = Property->GetDefaultValue ? Property->GetDefaultValue() : NULL;
        if (!Current)
            return false;
        Current->AddRef();
    }

    bool IsMet = ValueMatchesText(Property, Current, Text);
    Current->Release();
    return IsMet;
}

/* Checks whether the local class attribute contains ClassName as a whole token */
static bool
ElementHasClass(
    _In_ Element* Target,
    _In_opt_ const wchar_t* ClassName)
{
    static const wchar_t Separators[] = L" \t";

    if (!ClassName)
        return false;

    Value* ClassValue = Target->GetValue(Element::ClassProp, ROSUI_PROPERTY_VALUE_LOCAL, NULL);

    const wchar_t* Cursor = NULL;
    if (ClassValue->GetType() == (int)ValueType::String)
        Cursor = ClassValue->GetString();

    SIZE_T NameLength = wcslen(ClassName);
    bool IsFound = false;
    while (Cursor && *Cursor && !IsFound)
    {
        Cursor += wcsspn(Cursor, Separators);

        SIZE_T TokenLength = wcscspn(Cursor, Separators);
        if (TokenLength == NameLength && _wcsnicmp(Cursor, ClassName, NameLength) == 0)
            IsFound = true;

        Cursor += TokenLength;
    }

    ClassValue->Release();
    return IsFound;
}

/* The element's class must be the rule's type or derive from it */
static bool
IsElementOfType(
    _In_ Element* Target,
    _In_ IClassInfo* ElementType)
{
    for (IClassInfo* ClassInfo = Target->GetClassInfoW();
         ClassInfo;
         ClassInfo = ClassInfo->GetBaseClass())
    {
        if (ClassInfo == ElementType)
            return true;
    }

    return false;
}

void
StyleSheetImpl::Destroy()
{
    for (SheetRule* Rule : m_Rules)
    {
        for (const SheetDecl& Declaration : Rule->m_Declarations)
            Declaration.m_Value->Release();
        delete Rule;
    }

    delete[] m_ResourceId;
    delete this;
}

/* Superseded by AddStyleRule; the Cond and Decl marshalling was never usable */
HRESULT
StyleSheetImpl::AddRule(
    _In_opt_ const wchar_t** ResourceId,
    _In_opt_ IClassInfo* ElementType,
    _In_opt_ Cond** Conditions,
    _In_opt_ Decl** Declarations)
{
    return E_NOTIMPL;
}

void
StyleSheetImpl::AddStyleRule(
    _In_opt_ IClassInfo* ElementType,
    _In_ const std::vector<SheetCond>& Conditions,
    _In_ const std::vector<SheetDecl>& Declarations)
{
    if (m_IsImmutable)
        return;

    SheetRule* Rule = new SheetRule();
    Rule->m_ElementType = ElementType;
    Rule->m_Conditions = Conditions;
    Rule->m_Declarations = Declarations;
    m_Rules.push_back(Rule);
}

bool
StyleSheetImpl::RuleMatches(
    _In_ SheetRule* Rule,
    _In_ Element* Target)
{
    if (Rule->m_ElementType && !IsElementOfType(Target, Rule->m_ElementType))
        return false;

    for (const SheetCond& Condition : Rule->m_Conditions)
    {
        bool IsUnless = (Condition.m_ConditionType == ConditionType::Unless);
        bool IsMet;

        if (_wcsicmp(Condition.m_Name.c_str(), L"class") == 0)
        {
            IsMet = ElementHasClass(Target, Condition.m_Value.c_str());
        }
        else if (IsStateCondition(Condition.m_Name.c_str()))
        {
            bool WantsTrue = _wcsicmp(Condition.m_Value.c_str(), L"true") == 0;
            IsMet = (GetElementState(Target, Condition.m_Name.c_str()) == WantsTrue);
        }
        else
        {
            IsMet = PropertyConditionMet(Target, Condition.m_Name.c_str(), Condition.m_Value.c_str());
        }

        /* An unless condition holds when the test fails */
        if (IsMet == IsUnless)
            return false;
    }

    return true;
}

/* Rules are kept in document order, so the last matching declaration wins */
Value*
StyleSheetImpl::GetSheetValue(
    _In_ Element* Target,
    _In_ const PropertyInfo* Property,
    _Inout_opt_ DepRecs* Dependencies,
    _Inout_opt_ DeferCycle* Cycle,
    _Out_opt_ long* Status)
{
    Value* Result = NULL;

    for (SheetRule* Rule : m_Rules)
    {
        for (const SheetDecl& Declaration : Rule->m_Declarations)
        {
            if (Declaration.m_Property == Property && Declaration.m_Value && RuleMatches(Rule, Target))
                Result = Declaration.m_Value;
        }
    }

    if (Result)
        Result->AddRef();

    return Result;
}

void
StyleSheetImpl::MakeImmutable()
{
    m_IsImmutable = TRUE;
}

void
StyleSheetImpl::GetSheetDependencies(
    _In_ Element* Target,
    _In_ const PropertyInfo* Property,
    _Inout_opt_ DepRecs* Dependencies,
    _Inout_opt_ DeferCycle* Cycle,
    _Out_opt_ long* Status)
{
}

void
StyleSheetImpl::GetSheetScope(
    _In_ Element* Target,
    _Inout_opt_ DepRecs* Dependencies,
    _Inout_opt_ DeferCycle* Cycle,
    _Out_opt_ long* Status)
{
}

const wchar_t*
StyleSheetImpl::GetSheetResid()
{
    return m_ResourceId;
}

HRESULT
StyleSheetImpl::SetSheetResid(
    _In_ const wchar_t* ResourceId)
{
    if (m_ResourceId)
        delete[] m_ResourceId;

    return HStrDup(ResourceId, &m_ResourceId);
}

HRESULT
StyleSheetImpl::Initialize()
{
    m_IsImmutable = FALSE;
    m_ResourceId = NULL;
    return S_OK;
}

} // namespace DirectUI

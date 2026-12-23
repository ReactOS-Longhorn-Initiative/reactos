/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Modern text box element
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

namespace DirectUI
{

/* Normal (0x02), cascading (0x04) and cached (0x20) */
static const int PromptTextPropertyFlags = 0x26;

const PropertyInfo* TouchEdit2::properties[1] =
{
    TouchEdit2::PromptTextProp()
};

TouchEdit2::TouchEdit2()
{
}

TouchEdit2::~TouchEdit2()
{
}

HRESULT
WINAPI
TouchEdit2::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    TouchEdit2* NewEdit = new TouchEdit2();

    *Result = NewEdit;
    return NewEdit->Initialize(Parent, DeferCookie);
}

HRESULT
TouchEdit2::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

/* Ghosted hint text shown while the edit is empty */
const PropertyInfo*
WINAPI
TouchEdit2::PromptTextProp()
{
    static PropertyInfoData PromptTextData = {};
    static PropCapability PromptTextType = { ValueType::String, 0, UINT_MAX };
    static PropertyInfo PromptTextInfo =
    {
        L"PromptText",
        PromptTextPropertyFlags,
        0,
        &PromptTextType,
        NULL,
        Value::GetStringNull,
        &PromptTextData
    };

    return &PromptTextInfo;
}

LPCWSTR
TouchEdit2::GetPromptText(
    _Outptr_opt_ Value** TextValue)
{
    Value* PromptValue;
    LPCWSTR Text = NULL;

    PromptValue = GetValue(PromptTextProp(), ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    if (PromptValue->GetType() == (int)ValueType::String)
        Text = PromptValue->GetString();

    if (TextValue)
        *TextValue = PromptValue;
    else
        PromptValue->Release();

    return Text;
}

HRESULT
TouchEdit2::SetPromptText(
    _In_opt_z_ LPCWSTR Text)
{
    return SetValue(PromptTextProp(), ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateString(Text, NULL));
}

IClassInfo*
TouchEdit2::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo*
WINAPI
TouchEdit2::GetClassInfoPtr()
{
    return s_pClassInfo;
}

void
WINAPI
TouchEdit2::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
WINAPI
TouchEdit2::Register()
{
    return RosuiClassInfo<TouchEdit2, Element, StandardCreator<TouchEdit2>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"TouchEdit2",
        properties,
        _countof(properties),
        TRUE);
}

IClassInfo* TouchEdit2::s_pClassInfo;

} // namespace DirectUI

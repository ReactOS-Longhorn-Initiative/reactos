/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that binds a property to another element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

IClassInfo* Bind::s_pClassInfo;

Bind::Bind(
    _In_ const Bind& Other)
{
}

Bind::Bind()
{
}

Bind&
Bind::operator=(
    _In_ const Bind& Other)
{
    return *this;
}

Bind::~Bind()
{
}

const PropertyInfo*
WINAPI
Bind::ConnectProp()
{
    return NULL;
}

long
WINAPI
Bind::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Bind>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
Bind::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
Bind::PropertyProp()
{
    return NULL;
}

long
WINAPI
Bind::Register()
{
    return S_OK;
}

void
WINAPI
Bind::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
Bind::GetClassInfoW()
{
    return s_pClassInfo;
}

const wchar_t*
Bind::GetConnect(
    _Outptr_ Value** ValueHolder)
{
    return NULL;
}

const wchar_t*
Bind::GetProperty(
    _Outptr_ Value** ValueHolder)
{
    return NULL;
}

long
Bind::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

long
Bind::SetConnect(
    _In_z_ const wchar_t* Connect)
{
    return S_OK;
}

long
Bind::SetProperty(
    _In_z_ const wchar_t* Property)
{
    return S_OK;
}

} // namespace DirectUI

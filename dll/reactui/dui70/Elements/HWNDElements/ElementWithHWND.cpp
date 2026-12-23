/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Common base for elements that own a window
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

IClassInfo* ElementWithHWND::s_pClassInfo;

ElementWithHWND::ElementWithHWND(
    _In_ const ElementWithHWND& Other)
{
}

ElementWithHWND::ElementWithHWND()
{
}

ElementWithHWND::~ElementWithHWND()
{
}

ElementWithHWND&
ElementWithHWND::operator=(
    _In_ const ElementWithHWND& Other)
{
    return *this;
}

long
WINAPI
ElementWithHWND::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_result_maybenull_ Element** Result)
{
    *Result = NULL;
    return E_NOTIMPL;
}

IClassInfo*
WINAPI
ElementWithHWND::GetClassInfoPtr()
{
    return s_pClassInfo;
}

IClassInfo*
ElementWithHWND::GetClassInfoW()
{
    return s_pClassInfo;
}

long
WINAPI
ElementWithHWND::Register()
{
    return RosuiClassInfo<ElementWithHWND, Element, EmptyCreator<ElementWithHWND>>::Register(
        ROSUI_GLOBAL_CLASS, L"ElementWithHWND", NULL, 0, true);
}

void
WINAPI
ElementWithHWND::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

} // namespace DirectUI

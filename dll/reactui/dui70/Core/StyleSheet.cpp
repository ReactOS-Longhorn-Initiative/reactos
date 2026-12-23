/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Style sheet base class and factory
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

#include "StyleSheetImpl.h"

namespace DirectUI
{

StyleSheet::StyleSheet(
    _In_ const StyleSheet& Other)
{
}

StyleSheet::StyleSheet()
{
}

StyleSheet&
StyleSheet::operator=(
    _In_ const StyleSheet& Other)
{
    return *this;
}

long
WINAPI
StyleSheet::Create(
    _Outptr_ StyleSheet** Result)
{
    StyleSheetImpl* Sheet = new StyleSheetImpl();
    if (!Sheet)
        return E_OUTOFMEMORY;

    *Result = Sheet;
    return Sheet->Initialize();
}

} // namespace DirectUI

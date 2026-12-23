/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation range value pattern provider
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

RangeValueProvider::RangeValueProvider()
{
}

RangeValueProvider::~RangeValueProvider()
{
}

ULONG
STDMETHODCALLTYPE
RangeValueProvider::AddRef()
{
    return 0;
}

ProviderProxyCall
RangeValueProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
RangeValueProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
RangeValueProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
RangeValueProvider::SetValue(
    _In_ double NewValue)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
RangeValueProvider::get_IsReadOnly(
    _Out_ int* IsReadOnly)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
RangeValueProvider::get_LargeChange(
    _Out_ double* LargeChange)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
RangeValueProvider::get_Maximum(
    _Out_ double* Maximum)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
RangeValueProvider::get_Minimum(
    _Out_ double* Minimum)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
RangeValueProvider::get_SmallChange(
    _Out_ double* SmallChange)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
RangeValueProvider::get_Value(
    _Out_ double* CurrentValue)
{
    return S_OK;
}

} // namespace DirectUI

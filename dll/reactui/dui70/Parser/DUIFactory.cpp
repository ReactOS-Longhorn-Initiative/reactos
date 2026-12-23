/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     DUIFactory, loads DUIXML and creates element trees from it
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

DUIFactory::DUIFactory(
    _In_opt_ HWND Window) :
    m_HasError(FALSE),
    m_HInstance(NULL),
    m_Parser(NULL),
    m_Window(Window)
{
}

DUIFactory::~DUIFactory()
{
    ClearParser();
}

DUIFactory&
DUIFactory::operator=(
    _In_ const DUIFactory& Other)
{
    return *this;
}

HRESULT
DUIFactory::CreateParser()
{
    m_HasError = FALSE;
    ClearParser();

    /* The error context is m_HasError, which s_XMLParseError treats as the factory */
    HRESULT hr = DUIXmlParser::Create(&m_Parser, NULL, NULL,
                                      reinterpret_cast<ParseErrorCallback>(s_XMLParseError),
                                      &m_HasError);
    if (FAILED(hr))
        SetError(L"Error 0x08x creating parser", hr);

    return hr;
}

DUIXmlParser*
DUIFactory::DetachParser()
{
    m_Parser = NULL;
    return NULL;
}

DUIXmlParser*
DUIFactory::GetParser()
{
    return m_Parser;
}

long
DUIFactory::LoadFromBuffer(
    _In_reads_(BufferLength) const wchar_t* Buffer,
    _In_ UINT_PTR BufferLength,
    _In_ const wchar_t* ResId,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_opt_ Element** Result)
{
    /* TODO: not implemented */
    return S_OK;
}

long
DUIFactory::LoadFromFile(
    _In_z_ const wchar_t* FileName,
    _In_ const wchar_t* ResId,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_opt_ Element** Result)
{
    /* TODO: not implemented */
    return S_OK;
}

long
DUIFactory::LoadFromResource(
    _In_opt_ HINSTANCE Module,
    _In_ const wchar_t* ResourceName,
    _In_ const wchar_t* ResId,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_opt_ Element** Result,
    _In_opt_ const wchar_t* ResourceType)
{
    m_HInstance = Module;

    HRESULT hr = CreateParser();
    if (FAILED(hr))
        return hr;

    hr = m_Parser->SetXMLFromResource(ResourceName, L"UIFILE", Module, Module);

    if (Result)
    {
        hr = m_Parser->CreateElement(ResId, NULL, Parent, DeferCookie, Result);
        if (FAILED(hr))
            SetError(L"Can't find element with resid=main");
    }

    return hr;
}

void
__cdecl
DUIFactory::SetError(
    _Printf_format_string_ const wchar_t* Format,
    ...)
{
    m_HasError = TRUE;
}

void
__stdcall
DUIFactory::s_XMLParseError(
    _In_ const wchar_t* Error,
    _In_opt_ const wchar_t* Detail,
    _In_ int Line,
    _In_ DUIFactory* Factory)
{
    Factory->SetError(L"%ls '%ls' at line %d", Error, Detail, Line);
}

void
DUIFactory::ClearParser()
{
    /* TODO: not implemented */
}

} // namespace DirectUI

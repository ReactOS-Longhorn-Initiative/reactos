/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Records DUIXML element trees as byte code
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "DUIParseRecorder.h"

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

DUIParseRecorder::~DUIParseRecorder()
{
    Reset();
}

HRESULT
DUIParseRecorder::Create(
    _In_ DUIXmlParser* Parser,
    _Outptr_ DUIParseRecorder** Result)
{
    DUIParseRecorder* Recorder = new DUIParseRecorder();

    HRESULT hr = Recorder->Initialize(Parser);
    if (FAILED(hr))
    {
        delete Recorder;
        return hr;
    }

    *Result = Recorder;
    return hr;
}

HRESULT
DUIParseRecorder::Initialize(
    _In_ DUIXmlParser* Parser)
{
    m_XmlParser = Parser;
    return S_OK;
}

void
DUIParseRecorder::Reset()
{
    if (m_ResourceIds.empty())
        return;

    for (auto& Entry : m_ResourceIds)
    {
        delete[] Entry.first;
        delete Entry.second;
    }

    m_ResourceIds.clear();
}

HRESULT
DUIParseRecorder::CreateByteCode(
    _In_ const wchar_t* Name,
    _Outptr_ ByteCode** Result)
{
    DPRINT("Creating byte code %ws\n", Name);

    /* The map is keyed by pointer, so only the exact same string counts as recorded */
    if (m_ResourceIds.count(Name))
        return S_FALSE;

    LPCWSTR NameCopy;
    HRESULT hr = HStrDup(Name, &NameCopy);
    if (FAILED(hr))
        return hr;

    ByteCode* Code = new ByteCode();
    m_ResourceIds[NameCopy] = Code;
    *Result = Code;
    return hr;
}

HRESULT
DUIParseRecorder::GetByteCode(
    _In_ const wchar_t* ResId,
    _Outptr_ ByteCode** Result)
{
    for (auto& Entry : m_ResourceIds)
    {
        if (!_wcsicmp(ResId, Entry.first))
        {
            *Result = Entry.second;
            return S_OK;
        }
    }

    return ROSUI_E_MISSING_ATTRIBUTE;
}

HRESULT
DUIParseRecorder::RecordResId(
    _In_ const wchar_t* ResId)
{
    return CreateByteCode(ResId, &m_ByteCode);
}

HRESULT
DUIParseRecorder::InstantiateElement(
    _In_ LINEINFO Line,
    _In_ wchar_t** ElementName)
{
    ByteCodeCreateElement Record;
    Record.Base.Type = ByteCodeType_CreateElement;
    Record.DefinedAt = Line;
    Record.ElementType = ElementName;

    return m_ByteCode->Append(&Record, sizeof(Record));
}

HRESULT
DUIParseRecorder::SetValue(
    _In_ LINEINFO Line,
    _In_ LPCWSTR AttributeName,
    _In_ LPCWSTR AttributeValue)
{
    ByteCodeSetValue Record;
    Record.Base.Type = ByteCodeType_SetValue;

    LPCWSTR NameCopy;
    HRESULT hr = HStrDup(AttributeName, &NameCopy);
    if (FAILED(hr))
        return hr;

    LPCWSTR ValueCopy;
    hr = HStrDup(AttributeValue, &ValueCopy);
    if (FAILED(hr))
        return hr;

    Record.AttributeName = NameCopy;
    Record.AttributeValue = ValueCopy;
    Record.DefinedAt = Line;
    Record.ResolvedValue = NULL;
    Record.Property = NULL;

    return m_ByteCode->Append(&Record, sizeof(Record));
}

HRESULT
DUIParseRecorder::CreateLayout(
    _In_ LINEINFO Line,
    _In_ RosuiLayoutCreator Creator,
    _In_ int ParamCount,
    _In_reads_opt_(ParamCount) const int* Params)
{
    ByteCodeCreateLayout* Record;
    int Size;
    HRESULT hr;

    if (ParamCount < 0 || (ParamCount && !Params))
        return E_INVALIDARG;

    Size = (int)(FIELD_OFFSET(ByteCodeCreateLayout, Params) +
                 (ParamCount ? ParamCount : 1) * sizeof(*Record->Params));
    Record = (ByteCodeCreateLayout*)new BYTE[Size];
    ZeroMemory(Record, Size);

    Record->Base.Type = ByteCodeType_CreateLayout;
    Record->DefinedAt = Line;
    Record->Creator = Creator;
    Record->ParamCount = ParamCount;
    if (ParamCount)
        memcpy(Record->Params, Params, ParamCount * sizeof(*Params));

    hr = m_ByteCode->Append(Record, Size);
    delete[] (BYTE*)Record;
    return hr;
}

HRESULT
DUIParseRecorder::SetComputedValue(
    _In_ LINEINFO Line,
    _In_ const PropertyInfo* Property)
{
    ByteCodeComputedValue Record;
    Record.Base.Type = ByteCodeType_SetComputedValue;
    Record.DefinedAt = Line;
    Record.Property = Property;

    return m_ByteCode->Append(&Record, sizeof(Record));
}

HRESULT
DUIParseRecorder::AddArgs(
    _In_ LINEINFO Line)
{
    ByteCodeAddArgs Record;
    Record.Base.Type = ByteCodeType_AddArgs;
    Record.DefinedAt = Line;

    return m_ByteCode->Append(&Record, sizeof(Record));
}

HRESULT
DUIParseRecorder::PopToArgs(
    _In_ LINEINFO Line)
{
    ByteCodePopToArgs Record;
    Record.Base.Type = ByteCodeType_PopToArgs;
    Record.DefinedAt = Line;

    return m_ByteCode->Append(&Record, sizeof(Record));
}

} // namespace DirectUI

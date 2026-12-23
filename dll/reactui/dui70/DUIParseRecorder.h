/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Records DUIXML element trees as byte code, one stream per resid
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#pragma once

#include <map>
#include "ByteCode.h"

namespace DirectUI
{

class DUIParseRecorder
{
    ~DUIParseRecorder();

public:
    static HRESULT Create(_In_ DUIXmlParser* Parser, _Outptr_ DUIParseRecorder** Result);

    void Reset();
    HRESULT RecordResId(_In_ const wchar_t* ResId);
    HRESULT GetByteCode(_In_ const wchar_t* ResId, _Outptr_ ByteCode** Result);

    HRESULT InstantiateElement(_In_ LINEINFO Line, _In_ wchar_t** ElementName);
    HRESULT SetValue(_In_ LINEINFO Line, _In_ LPCWSTR AttributeName, _In_ LPCWSTR AttributeValue);
    HRESULT CreateLayout(_In_ LINEINFO Line, _In_ RosuiLayoutCreator Creator, _In_ int ParamCount,
                         _In_reads_opt_(ParamCount) const int* Params);
    HRESULT SetComputedValue(_In_ LINEINFO Line, _In_ const PropertyInfo* Property);
    HRESULT AddArgs(_In_ LINEINFO Line);
    HRESULT PopToArgs(_In_ LINEINFO Line);

    ByteCode* GetMainBytecode()
    {
        return m_ByteCode;
    }

private:
    HRESULT Initialize(_In_ DUIXmlParser* Parser);
    HRESULT CreateByteCode(_In_ const wchar_t* Name, _Outptr_ ByteCode** Result);

    /* Stream that recording currently appends to */
    ByteCode* m_ByteCode;
    DUIXmlParser* m_XmlParser;
    std::map<const wchar_t*, ByteCode*> m_ResourceIds;
};

} // namespace DirectUI

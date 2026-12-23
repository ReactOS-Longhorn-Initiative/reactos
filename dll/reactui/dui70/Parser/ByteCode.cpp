/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Recorded DUIXML byte code storage
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "ByteCode.h"

namespace DirectUI
{

ByteCode::~ByteCode()
{
    for (ByteCodeData* Entry : m_Entries)
    {
        delete Entry->Record;
        delete Entry;
    }

    m_Entries.clear();
}

HRESULT
ByteCode::Append(
    _In_reads_bytes_(Size) void* Data,
    _In_ int Size)
{
    BYTE* RecordCopy = new BYTE[Size];
    memcpy(RecordCopy, Data, Size);

    ByteCodeData* Entry = new ByteCodeData();
    Entry->Record = reinterpret_cast<ByteCodeBase*>(RecordCopy);
    Entry->Size = Size;

    m_Entries.push_back(Entry);
    return S_OK;
}

} // namespace DirectUI

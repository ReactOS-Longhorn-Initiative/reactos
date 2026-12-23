/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Recorded DUIXML byte code records
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#pragma once

#include <list>

namespace DirectUI
{

enum ByteCodeType
{
    ByteCodeType_CreateElement = 0,
    ByteCodeType_PopToArgs = 1,
    ByteCodeType_AddArgs = 2,
    ByteCodeType_SetValue = 3,
    ByteCodeType_CreateLayout = 4,
    ByteCodeType_GetSheet = 5,
    ByteCodeType_SetComputedValue = 6,
};

struct ByteCodeBase
{
    ByteCodeType Type;
};

struct ByteCodeCreateElement
{
    ByteCodeBase Base;
    LINEINFO DefinedAt;

    /* Element type name; a wchar_t* stored in this slot */
    wchar_t** ElementType;
    DWORD Initialized;
};

struct ByteCodePopToArgs
{
    ByteCodeBase Base;
    LINEINFO DefinedAt;
};

struct ByteCodeAddArgs
{
    ByteCodeBase Base;
    LINEINFO DefinedAt;
};

struct ByteCodeSetValue
{
    ByteCodeBase Base;
    LINEINFO DefinedAt;
    LPCWSTR AttributeName;
    LPCWSTR AttributeValue;

    /* Resolved on first replay and reused afterwards */
    Value* ResolvedValue;
    PropertyInfo* Property;
};

/* Value factory of a layout class, as in BorderLayout::Create(int, int*, Value**) */
typedef HRESULT (WINAPI* RosuiLayoutCreator)(
    _In_ int ParamCount,
    _In_reads_opt_(ParamCount) int* Params,
    _Outptr_ Value** Result);

/* Creates a fresh layout object for each element replayed; ParamCount ints follow the record */
struct ByteCodeCreateLayout
{
    ByteCodeBase Base;
    LINEINFO DefinedAt;
    RosuiLayoutCreator Creator;
    int ParamCount;
    int Params[1];
};

struct ByteCodeComputedValue
{
    ByteCodeBase Base;
    LINEINFO DefinedAt;
    const PropertyInfo* Property;
};

struct ByteCodeData
{
    int Size;
    ByteCodeBase* Record;
};

class ByteCode
{
public:
    std::list<ByteCodeData*> m_Entries;

    ~ByteCode();
    HRESULT Append(_In_reads_bytes_(Size) void* Data, _In_ int Size);
};

} // namespace DirectUI

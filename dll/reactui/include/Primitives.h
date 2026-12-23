/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Property metadata and primitive ReactUI structures
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

struct Cursor
{
};

struct Graphic
{
};

struct EnumMap
{
    const wchar_t** Name;
    int Value;
};

struct PropCapability
{
    ValueType Type : 6;
    UINT Other : 26;
    UINT Reserved;
};

/*
 * Mutable per-property registration state. Apps place PropertyInfo statics in read-only
 * data, so everything updated at Register time lives in this side table, as in the original.
 */
struct PropertyInfoData
{
    Value* DefaultValue;
    int Index;
    int GlobalIndex;
    struct IClassInfo* Owner;
    LONG RefCount;
};

struct PropertyInfo
{
    const wchar_t* Name;
    int Flags;
    int GroupFlags;

    PropCapability* Capability;

    struct
    {
        const wchar_t* Name;
        int Value;
    }* EnumValueMap;

    Value* (WINAPI* GetDefaultValue)();
    PropertyInfoData* Data;
};

struct DepRecs
{
};

struct Cond
{
    int Reserved1;
    int Reserved2;
    int Reserved3;
    int Reserved4;
};

struct Decl
{
    PropertyInfo base;
};

/* Reference for GetAdjacent: the element and rectangle navigation starts from */
struct UILIB_API NavReference
{
public:
    void Init(_In_ Element* Target, _In_opt_ RECT* Bounds);
    NavReference& operator=(_In_ const NavReference& Other);

    UINT cbSize;
    Element* pe;
    RECT* prc;
};

} // namespace DirectUI

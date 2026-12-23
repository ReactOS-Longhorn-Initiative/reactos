/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Event identifiers and shared forward declarations
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

class UID
{
public:
    /* User defined so UID is returned through a hidden pointer (x64 return value rules) */
    UID()
    {
    }

    void* m_Value{};
};

inline bool
operator==(
    _In_ UID Id,
    _In_ UID (*EventIdProc)(void))
{
    return Id.m_Value == EventIdProc().m_Value;
}

namespace DirectUI
{

/* Implemented by DialogElement; a struct, which matters for Button's mangled exports */
struct IDialogElement;

typedef class ProviderProxy* (__stdcall* ProviderProxyCall)(class Element*);

/* One TableLayout column: alignments, and a width in pixels or a percentage */
struct CellInfo
{
    unsigned int XAlign;
    unsigned int YAlign;
    int Width;
};

} // namespace DirectUI

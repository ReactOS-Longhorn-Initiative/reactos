/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element class registry
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CClassFactory
{
public:
    IClassInfo* WINAPI Get(_In_ const wchar_t* Name, _In_opt_ HINSTANCE Module);
    HRESULT WINAPI GetNextClassId();
    HRESULT WINAPI Initialize();
    HRESULT WINAPI ModuleAddRef(_In_opt_ HINSTANCE Module);
    HRESULT WINAPI ModuleRelease(_In_opt_ HINSTANCE Module);
    HRESULT WINAPI Register(_In_opt_ IClassInfo* ClassInfo);
    HRESULT WINAPI Create(_Outptr_result_maybenull_ CClassFactory** Factory);
    IClassInfo* WINAPI GetExact(_In_ bool IsGlobal, _In_ const wchar_t* Name,
                                _In_opt_ HINSTANCE Module);
};

} // namespace DirectUI

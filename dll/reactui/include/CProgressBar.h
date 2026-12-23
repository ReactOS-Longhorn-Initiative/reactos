/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Progress bar common control wrapper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCProgressBar : public CCBase
{
public:
    CCProgressBar(_In_ const CCProgressBar& Other);
    CCProgressBar();
    virtual ~CCProgressBar();
    CCProgressBar& operator=(_In_ const CCProgressBar& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT Initialize(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnInput(_Inout_ InputEvent* Input);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

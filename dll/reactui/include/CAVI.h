/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Animation common control wrapper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCAVI : public CCBase
{
public:
    CCAVI(_In_ const CCAVI& Other);
    CCAVI();
    CCAVI& operator=(_In_ const CCAVI& Other);

    virtual ~CCAVI();
    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    void Play(_In_ HWND Control);
    void Stop();
    virtual IClassInfo* GetClassInfoW();

protected:
    virtual void PostCreate(_In_ HWND Control);

private:
    void OpenAnimation(_In_ HWND Control);

    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

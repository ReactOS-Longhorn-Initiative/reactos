/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     SysLink common control wrapper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCSysLink : public CCBase
{
public:
    CCSysLink(_In_ const CCSysLink& Other);
    CCSysLink();
    virtual ~CCSysLink();
    CCSysLink& operator=(_In_ const CCSysLink& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual bool OnLostDialogFocus(_In_opt_ IDialogElement* Dialog);
    virtual bool OnReceivedDialogFocus(_In_opt_ IDialogElement* Dialog);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

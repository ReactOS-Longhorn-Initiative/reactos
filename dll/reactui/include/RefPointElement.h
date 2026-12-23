/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that exposes a reference point
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API RefPointElement : public Element
{
public:
    RefPointElement(_In_ const RefPointElement& Other);
    RefPointElement();
    virtual ~RefPointElement();
    RefPointElement& operator=(_In_ const RefPointElement& Other);

    static const PropertyInfo* WINAPI ActualReferencePointProp();
    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static Element* WINAPI FindRefPoint(_In_ Element* Start, _Out_opt_ POINT* ReferencePoint);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI ReferencePointProp();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static RefPointElement* WINAPI Locate(_In_ Element* Start);

    const POINT* GetActualReferencePoint(_Outptr_ Value** ValueOut);
    const POINT* GetReferencePoint(_Outptr_ Value** ValueOut);
    HRESULT Initialize(_In_ UINT ActiveFlags, _In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);
    HRESULT SetReferencePoint(_In_ int X, _In_ int Y);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                   _In_ Value* OldValue, _In_ Value* NewValue);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

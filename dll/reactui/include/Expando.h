/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Expandable element with an arrow button and clipped content
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Expando : public Expandable
{
public:
    Expando(_In_ const Expando& Other);
    Expando();
    virtual ~Expando();
    Expando& operator=(_In_ const Expando& Other);

    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();

    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    virtual HRESULT Add(_In_reads_(Count) Element** Elements, _In_ UINT Count);
    virtual IClassInfo* GetClassInfoW();
    virtual void OnEvent(_In_ Event* EventData);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                   _In_ Value* OldValue, _In_ Value* NewValue);

protected:
    static ATOM WINAPI Arrow();
    static ATOM WINAPI Clipper();
    void UpdateChildren(_In_ Value* NewValue);

private:
    static ATOM _atmArrow;
    static ATOM _atmClipper;
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

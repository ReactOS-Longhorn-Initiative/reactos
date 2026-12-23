/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that navigates between a set of pages
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Browser : public Element
{
public:
    Browser(_In_ const Browser& Other);
    Browser();
    Browser& operator=(_In_ const Browser& Other);
    virtual ~Browser();

    static long __stdcall Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static UID __stdcall Entered();
    static IClassInfo* __stdcall GetClassInfoPtr();
    static UID __stdcall Leaving();
    static long __stdcall Register();
    static void __stdcall SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static UID __stdcall StartNavigate();

    Element* GetCurrentPage();
    unsigned short GetCurrentPageID();
    class Pages* GetPages();
    long Initialize(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnEvent(_In_ Event* EventInfo);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);

private:
    int FireNavigate(_In_ unsigned short PageId);
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

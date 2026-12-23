/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Browser page and page collection elements
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Page : public Macro
{
public:
    Page(_In_ const Page& Other);
    Page();
    virtual ~Page();
    Page& operator=(_In_ const Page& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    virtual IClassInfo* GetClassInfoW();

private:
    static IClassInfo* s_pClassInfo;
};

class UILIB_API Pages : public Element
{
public:
    Pages(_In_ const Pages& Other);
    Pages();
    virtual ~Pages();
    Pages& operator=(_In_ const Pages& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    UINT GetCount();
    Element* GetPage(_In_ UINT Index);
    Element* GetPage(_In_z_ LPCWSTR Name);
    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);
    void SetNoBrowseOnFirstAdd();

    virtual HRESULT Add(_In_reads_(Count) Element** Elements, _In_ UINT Count);
    virtual IClassInfo* GetClassInfoW();

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

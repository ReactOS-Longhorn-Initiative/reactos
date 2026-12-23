/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element with an expanded/collapsed state
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Expandable : public Element
{
public:
    Expandable(_In_ const Expandable& Other);
    Expandable();
    virtual ~Expandable();
    Expandable& operator=(_In_ const Expandable& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static const PropertyInfo* WINAPI ExpandedProp();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    bool GetExpanded();
    HRESULT SetExpanded(_In_ bool Expanded);

    virtual IClassInfo* GetClassInfoW();

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

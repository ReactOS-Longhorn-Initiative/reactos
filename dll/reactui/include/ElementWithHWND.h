/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Common base for elements that own a window
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ElementWithHWND : public Element
{
public:
    ElementWithHWND(_In_ const ElementWithHWND& Other);
    ElementWithHWND();
    ElementWithHWND& operator=(_In_ const ElementWithHWND& Other);

    virtual ~ElementWithHWND();

    static long WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                              _Outptr_result_maybenull_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static long WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    virtual IClassInfo* GetClassInfoW();

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

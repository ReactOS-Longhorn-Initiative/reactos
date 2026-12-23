/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Expandable element that clips its content
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Clipper : public Expandable
{
public:
    Clipper(_In_ Clipper const& Other);
    Clipper();
    virtual ~Clipper();
    Clipper& operator=(_In_ Clipper const& Other);

    static long __stdcall Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* __stdcall GetClassInfoPtr();
    static long __stdcall Register();
    static void __stdcall SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    long Initialize(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    virtual void _SelfLayoutDoLayout(_In_ int Width, _In_ int Height);
    virtual SIZE _SelfLayoutUpdateDesiredSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                              _In_ Surface* RenderSurface);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI

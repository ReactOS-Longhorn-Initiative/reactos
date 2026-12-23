/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Placeholder touch controls that third-party markup instantiates
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

/* Creates through the Element base, keeps a class info slot per class and registers by name */
#define ROSUI_IMPLEMENT_MINIMAL_CONTROL(ClassName, BaseClassName, PropertyTable, PropertyCount) \
    HRESULT                                                                                 \
    WINAPI                                                                                  \
    ClassName::Create(                                                                      \
        _In_opt_ Element* Parent,                                                           \
        _Inout_opt_ DWORD* DeferCookie,                                                     \
        _Outptr_ Element** Result)                                                          \
    {                                                                                       \
        ClassName* NewElement = HNewAndZero<ClassName>();                                   \
                                                                                            \
        if (!NewElement)                                                                    \
            return E_OUTOFMEMORY;                                                           \
        *Result = NewElement;                                                               \
        return NewElement->Element::Initialize(0, Parent, DeferCookie);                     \
    }                                                                                       \
                                                                                            \
    IClassInfo*                                                                             \
    ClassName::GetClassInfoW()                                                              \
    {                                                                                       \
        return s_pClassInfo;                                                                \
    }                                                                                       \
                                                                                            \
    IClassInfo*                                                                             \
    WINAPI                                                                                  \
    ClassName::GetClassInfoPtr()                                                            \
    {                                                                                       \
        return s_pClassInfo;                                                                \
    }                                                                                       \
                                                                                            \
    void                                                                                    \
    WINAPI                                                                                  \
    ClassName::SetClassInfoPtr(                                                             \
        _In_opt_ IClassInfo* ClassInfo)                                                     \
    {                                                                                       \
        s_pClassInfo = ClassInfo;                                                           \
    }                                                                                       \
                                                                                            \
    HRESULT                                                                                 \
    WINAPI                                                                                  \
    ClassName::Register()                                                                   \
    {                                                                                       \
        return RosuiClassInfo<ClassName, BaseClassName, StandardCreator<ClassName>>::Register( \
            ROSUI_GLOBAL_CLASS,                                                               \
            L#ClassName,                                                                    \
            PropertyTable,                                                                  \
            PropertyCount,                                                                  \
            TRUE);                                                                          \
    }                                                                                       \
                                                                                            \
    IClassInfo* ClassName::s_pClassInfo;

namespace DirectUI
{

const PropertyInfo* TouchScrollBar::properties[2] =
{
    TouchScrollBar::VerticalProp(),
    TouchScrollBar::ProportionalProp()
};

ROSUI_IMPLEMENT_MINIMAL_CONTROL(ModernProgressRing, Element, NULL, 0)
ROSUI_IMPLEMENT_MINIMAL_CONTROL(InternalRichText, RichText, NULL, 0)
ROSUI_IMPLEMENT_MINIMAL_CONTROL(TouchScrollBar, Element, TouchScrollBar::properties,
                                _countof(TouchScrollBar::properties))
ROSUI_IMPLEMENT_MINIMAL_CONTROL(TouchCarouselScrollBar, TouchScrollBar, NULL, 0)
ROSUI_IMPLEMENT_MINIMAL_CONTROL(TouchRepeatButton, TouchButton, NULL, 0)
ROSUI_IMPLEMENT_MINIMAL_CONTROL(TouchEditInner, Element, NULL, 0)

} // namespace DirectUI

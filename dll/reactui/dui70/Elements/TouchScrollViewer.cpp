/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Touch scroll container element
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"

namespace DirectUI
{

const PropertyInfo* TouchScrollViewer::properties[5] =
{
    TouchScrollViewer::InteractionModeProp(),
    TouchScrollViewer::XScrollableProp(),
    TouchScrollViewer::YScrollableProp(),
    TouchScrollViewer::XBarVisibilityProp(),
    TouchScrollViewer::YBarVisibilityProp()
};

TouchScrollViewer::TouchScrollViewer()
{
}

TouchScrollViewer::~TouchScrollViewer()
{
}

HRESULT
WINAPI
TouchScrollViewer::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    TouchScrollViewer* NewViewer = new TouchScrollViewer();

    *Result = NewViewer;
    return NewViewer->Initialize(Parent, DeferCookie);
}

HRESULT
TouchScrollViewer::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

HRESULT
TouchScrollViewer::GetVScrollbar(
    _Outptr_result_maybenull_ Element** ScrollBar)
{
    /* The scroll bar children are not created yet */
    if (!ScrollBar)
        return E_INVALIDARG;

    *ScrollBar = NULL;
    return S_OK;
}

HRESULT
TouchScrollViewer::GetHScrollbar(
    _Outptr_result_maybenull_ Element** ScrollBar)
{
    if (!ScrollBar)
        return E_INVALIDARG;

    *ScrollBar = NULL;
    return S_OK;
}

HRESULT
TouchScrollViewer::SetInteractionMode(
    _In_ int Mode)
{
    return SetValue(InteractionModeProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateInt(Mode));
}

int
TouchScrollViewer::GetInteractionMode()
{
    Value* ModeValue;
    int Mode = 0;

    ModeValue = GetValue(InteractionModeProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    if (ModeValue->GetType() == (int)ValueType::Int)
        Mode = ModeValue->GetInt();

    ModeValue->Release();
    return Mode;
}

void
TouchScrollViewer::GetVisibleRect(
    _Out_opt_ RECT* VisibleRect)
{
    if (!VisibleRect)
        return;

    *VisibleRect = RECT{0, 0, 0, 0};

    /* Without scrolling the visible area is the viewer's own bounds */
    if (m_Gadget)
        GetGadgetRect(m_Gadget, VisibleRect, 0);
}

IClassInfo*
TouchScrollViewer::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo*
WINAPI
TouchScrollViewer::GetClassInfoPtr()
{
    return s_pClassInfo;
}

void
WINAPI
TouchScrollViewer::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
WINAPI
TouchScrollViewer::Register()
{
    return RosuiClassInfo<TouchScrollViewer, Element, StandardCreator<TouchScrollViewer>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"TouchScrollViewer",
        properties,
        _countof(properties),
        TRUE);
}

IClassInfo* TouchScrollViewer::s_pClassInfo;

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout that flows children down columns
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"
#include "FlowLayoutData.h"

namespace DirectUI
{

VerticalFlowLayout::VerticalFlowLayout(
    _In_ VerticalFlowLayout const& Other)
{
}

VerticalFlowLayout::VerticalFlowLayout()
{
}

VerticalFlowLayout::~VerticalFlowLayout()
{
}

VerticalFlowLayout&
VerticalFlowLayout::operator=(
    _In_ VerticalFlowLayout const& Other)
{
    return *this;
}

HRESULT
WINAPI
VerticalFlowLayout::Create(
    _In_ int ParamCount,
    _In_reads_(ParamCount) int* Params,
    _Outptr_ Value** Result)
{
    /* wrap, column block alignment (x), child alignment in a column (x), column alignment (y) */
    int Settings[4] = { 1, ROSUI_FLOW_ALIGN_NEAR, ROSUI_FLOW_ALIGN_CENTER, ROSUI_FLOW_ALIGN_NEAR };
    Layout* NewLayout;
    HRESULT hr;
    int i;

    *Result = NULL;

    if (ParamCount >= 1 && ParamCount <= (int)_countof(Settings))
    {
        for (i = 0; i < ParamCount; i++)
            Settings[i] = Params[i];
    }

    hr = Create(Settings[0] != 0, Settings[1], Settings[2], Settings[3], &NewLayout);
    if (FAILED(hr))
        return hr;

    *Result = Value::CreateLayout(NewLayout);
    if (!*Result)
    {
        NewLayout->Destroy();
        return E_OUTOFMEMORY;
    }

    return S_OK;
}

HRESULT
WINAPI
VerticalFlowLayout::Create(
    _In_ bool Wrap,
    _In_ unsigned int HorizontalAlign,
    _In_ unsigned int LineAlign,
    _In_ unsigned int VerticalAlign,
    _Outptr_ Layout** Result)
{
    VerticalFlowLayout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<VerticalFlowLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize(Wrap, HorizontalAlign, LineAlign, VerticalAlign);
    *Result = NewLayout;
    return S_OK;
}

int
VerticalFlowLayout::GetLine(
    _In_ Element* Container,
    _In_ Element* Child)
{
    RosuiFlowLayoutData* Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);

    return Data ? RosuiFlowFindLine(this, Data, true, Container, Child) : -1;
}

/* HorizontalAlign places the block of columns, LineAlign a child across its column and
   VerticalAlign each column along y */
void
VerticalFlowLayout::Initialize(
    _In_ bool Wrap,
    _In_ unsigned int HorizontalAlign,
    _In_ unsigned int LineAlign,
    _In_ unsigned int VerticalAlign)
{
    RosuiFlowLayoutData* Data;

    Layout::Initialize();

    Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);
    if (!Data)
        return;

    Data->Wrap = Wrap;
    Data->BlockAlign = HorizontalAlign;
    Data->ItemAlign = LineAlign;
    Data->LineAlign = VerticalAlign;
    Data->Desired.cx = 0;
    Data->Desired.cy = 0;
    Data->Lines.clear();
}

void
VerticalFlowLayout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
    RosuiFlowLayoutData* Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);

    if (Data)
        RosuiFlowArrange(this, Data, true, Container, Width, Height, _fCacheDirty);
}

Element*
VerticalFlowLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    RosuiFlowLayoutData* Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);

    if (NavigateDirection & ROSUI_NAV_LOGICAL)
        return ROSUI_GA_NOT_HANDLED;

    if (!Data)
        return NULL;

    return RosuiFlowGetAdjacent(this, Data, true, Container, From, NavigateDirection, Reference,
                                Flags, _fCacheDirty);
}

SIZE
VerticalFlowLayout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    return BuildCacheInfo(Container, ConstraintWidth, ConstraintHeight, RenderSurface, false);
}

SIZE
VerticalFlowLayout::BuildCacheInfo(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface,
    _In_ bool IsRealSize)
{
    RosuiFlowLayoutData* Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);

    if (!Data)
        return SizeZero();

    return RosuiFlowMeasure(this, Data, true, Container, ConstraintWidth, ConstraintHeight,
                            RenderSurface, &_fCacheDirty);
}

SIZE
WINAPI
VerticalFlowLayout::SizeZero()
{
    SIZE Zero = { 0, 0 };
    return Zero;
}

} // namespace DirectUI

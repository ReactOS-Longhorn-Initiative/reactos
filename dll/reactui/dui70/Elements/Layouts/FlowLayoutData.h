/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared engine of FlowLayout and VerticalFlowLayout
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <vector>

namespace DirectUI
{

/* Alignment values used by both flow layouts */
static const UINT ROSUI_FLOW_ALIGN_NEAR = 0;
static const UINT ROSUI_FLOW_ALIGN_FAR = 1;
static const UINT ROSUI_FLOW_ALIGN_CENTER = 2;
static const UINT ROSUI_FLOW_ALIGN_JUSTIFY = 3;

/*
 * Children run along the main axis and wrap into lines stacked on the cross axis.
 * FlowLayout runs along x, VerticalFlowLayout along y.
 */
struct RosuiFlowLine
{
    int Length;
    int Thickness;
    int Offset;
    UINT First;

    /* Main axis offset of each child of the line */
    std::vector<int> Positions;
};

class RosuiFlowLayoutData : public RosuiLayoutData
{
public:
    static const RosuiLayoutDataKind DataKind = RosuiLayoutData_Flow;

    RosuiFlowLayoutData()
        : RosuiLayoutData(DataKind),
          Wrap(true),
          BlockAlign(ROSUI_FLOW_ALIGN_NEAR),
          LineAlign(ROSUI_FLOW_ALIGN_NEAR),
          ItemAlign(ROSUI_FLOW_ALIGN_CENTER)
    {
        Desired.cx = 0;
        Desired.cy = 0;
    }

    bool Wrap;

    /* Cross axis placement of the block of lines */
    UINT BlockAlign;

    /* Main axis placement of each line */
    UINT LineAlign;

    /* Cross axis placement of each child within its line */
    UINT ItemAlign;

    SIZE Desired;
    std::vector<RosuiFlowLine> Lines;
};

SIZE
RosuiFlowMeasure(
    _In_ Layout* Owner,
    _In_ RosuiFlowLayoutData* Data,
    _In_ bool IsVertical,
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* RenderSurface,
    _Inout_ bool* IsCacheDirty);

void
RosuiFlowArrange(
    _In_ Layout* Owner,
    _In_ RosuiFlowLayoutData* Data,
    _In_ bool IsVertical,
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height,
    _In_ bool IsCacheDirty);

/* Keyboard navigation over the lines of either flow layout */
Element*
RosuiFlowGetAdjacent(
    _In_ Layout* Owner,
    _In_ RosuiFlowLayoutData* Data,
    _In_ bool IsVertical,
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int Direction,
    _In_opt_ const NavReference* Reference,
    _In_ unsigned long Flags,
    _In_ bool IsCacheDirty);

int
RosuiFlowFindLine(
    _In_ Layout* Owner,
    _In_ RosuiFlowLayoutData* Data,
    _In_ bool IsVertical,
    _In_ Element* Container,
    _In_ Element* Child);

} // namespace DirectUI

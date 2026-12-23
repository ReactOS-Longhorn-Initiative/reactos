/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scoring used to pick keyboard navigation targets
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

struct UILIB_API NavScoring
{
public:
    void Init(_In_ Element* Relative, _In_ int Direction, _In_opt_ const NavReference* Reference);
    NavScoring& operator=(_In_ const NavScoring& Other);
    int TrackScore(_In_ Element* Current, _In_ Element* Child);
    int Try(_In_ Element* Child, _In_ int Direction, _In_opt_ const NavReference* Reference,
            _In_ DWORD Flags);

    int iHighScore;
    Element* peWinner;
    int iBaseIndex;
    int iLow;
    int iHigh;
    int iMajorityScore;
};

} // namespace DirectUI

/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Keyboard navigation helper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API DuiNavigate
{
public:
    static Element* WINAPI Navigate(_In_ Element* From,
                                    _In_opt_ DynamicArray<Element*, 0>* Candidates,
                                    _In_ int Direction);
    DuiNavigate& operator=(_In_ const DuiNavigate& Other);
};

} // namespace DirectUI

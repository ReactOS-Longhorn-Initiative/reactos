/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     State of BorderLayout and ShellBorderLayout objects
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <vector>

namespace DirectUI
{

class RosuiBorderLayoutData : public RosuiLayoutData
{
public:
    static const RosuiLayoutDataKind DataKind = RosuiLayoutData_Border;

    RosuiBorderLayoutData()
        : RosuiLayoutData(DataKind),
          Client(NULL),
          HasTabOrder(false)
    {
        Desired.cx = 0;
        Desired.cy = 0;
    }

    /* The child docked with layoutpos client, placed in what is left over */
    Element* Client;
    SIZE Desired;

    /* ShellBorderLayout: children in tab order, built on demand */
    std::vector<Element*> TabOrder;
    bool HasTabOrder;
};

} // namespace DirectUI

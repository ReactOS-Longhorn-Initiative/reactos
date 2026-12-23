/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scoped font selection for an element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API FontCheckOut
{
public:
    FontCheckOut(_In_ Element* Source, _In_ HDC DeviceContext);
    ~FontCheckOut();
    FontCheckOut& operator=(_In_ const FontCheckOut& Other);
};

} // namespace DirectUI

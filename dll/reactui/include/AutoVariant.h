/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     VARIANT holder placeholder
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "types.h"

namespace DirectUI
{

class UILIB_API AutoVariant
{
public:
    AutoVariant();
    AutoVariant& operator=(_In_ const AutoVariant& Other);
    ~AutoVariant();
};

} // namespace DirectUI

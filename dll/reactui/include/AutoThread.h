/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scoped DirectUI thread initialization
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API AutoThread
{
public:
    AutoThread();
    ~AutoThread();
    AutoThread& operator=(_In_ const AutoThread& Other);
    HRESULT Init();
};

} // namespace DirectUI

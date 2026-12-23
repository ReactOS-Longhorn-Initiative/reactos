/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scoped critical section release
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API AutoLock
{
public:
    AutoLock(_In_ LPCRITICAL_SECTION CriticalSection);
    AutoLock& operator=(_In_ const AutoLock& Other);
    ~AutoLock();

private:
    CRITICAL_SECTION* m_CriticalSection;
};

} // namespace DirectUI

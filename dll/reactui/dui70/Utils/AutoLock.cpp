/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scoped critical section release
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

AutoLock::AutoLock(
    _In_ LPCRITICAL_SECTION CriticalSection) :
    m_CriticalSection(CriticalSection)
{
}

AutoLock&
AutoLock::operator=(
    _In_ const AutoLock& Other)
{
    m_CriticalSection = Other.m_CriticalSection;
    return *this;
}

/* The caller enters the section; the lock only leaves it */
AutoLock::~AutoLock()
{
    LeaveCriticalSection(m_CriticalSection);
}

} // namespace DirectUI

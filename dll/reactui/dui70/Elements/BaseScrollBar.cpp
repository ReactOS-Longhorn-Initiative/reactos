/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared scroll bar logic used by the scroll bar elements
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

BaseScrollBar::BaseScrollBar(
    _In_ BaseScrollBar const& Other)
{
}

BaseScrollBar::BaseScrollBar()
{
}

BaseScrollBar&
BaseScrollBar::operator=(
    _In_ BaseScrollBar const& Other)
{
    return *this;
}

void
BaseScrollBar::LineUp(
    _In_ unsigned int Count)
{
}

void
BaseScrollBar::LineDown(
    _In_ unsigned int Count)
{
}

void
BaseScrollBar::PageUp(
    _In_ unsigned int Count)
{
}

void
BaseScrollBar::PageDown(
    _In_ unsigned int Count)
{
}

void
BaseScrollBar::End()
{
}

void
BaseScrollBar::Home()
{
}

bool
BaseScrollBar::IsPinned()
{
    return false;
}

bool
BaseScrollBar::IsScrollable()
{
    return false;
}

void
BaseScrollBar::OnMaximumChanged(
    _In_ Value* NewValue)
{
}

void
BaseScrollBar::OnMinimumChanged(
    _In_ Value* NewValue)
{
}

void
BaseScrollBar::OnPageChanged(
    _In_ Value* NewValue)
{
}

bool
BaseScrollBar::OnPageChanging(
    _In_ Value* NewValue)
{
    return false;
}

void
BaseScrollBar::OnPositionChanged(
    _In_ Value* NewValue)
{
}

bool
BaseScrollBar::OnPositionChanging(
    _In_ Value* NewValue)
{
    return false;
}

UID
WINAPI
BaseScrollBar::Scroll()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

void
BaseScrollBar::SetPinned(
    _In_ bool Pinned)
{
}

int
BaseScrollBar::GetPageInc()
{
    return 0;
}

} // namespace DirectUI

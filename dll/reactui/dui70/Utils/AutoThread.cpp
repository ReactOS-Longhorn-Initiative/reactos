/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scoped DirectUI thread initialization
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

/* Thread mode passed to InitThread by AutoThread::Init */
#define ROSUI_AUTOTHREAD_MODE 2

namespace DirectUI
{

AutoThread::AutoThread()
{
}

AutoThread::~AutoThread()
{
    UnInitThread();
}

AutoThread&
AutoThread::operator=(
    _In_ const AutoThread& Other)
{
    return *this;
}

HRESULT
AutoThread::Init()
{
    return InitThread(ROSUI_AUTOTHREAD_MODE);
}

} // namespace DirectUI

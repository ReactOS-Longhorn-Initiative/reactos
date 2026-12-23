/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Reference counting base for pattern providers
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

namespace DirectUI
{

RefcountBase::RefcountBase()
    : _refCount(1)
{
}

RefcountBase::~RefcountBase()
{
}

long
RefcountBase::AddRef()
{
    return InterlockedIncrement(&_refCount);
}

/* Objects come from the process heap (AccHNew), so the last release frees them there */
long
RefcountBase::Release()
{
    long Count = InterlockedDecrement(&_refCount);

    if (!Count)
        AccHDelete(this);

    return Count;
}

} // namespace DirectUI

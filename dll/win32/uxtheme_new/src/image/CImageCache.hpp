/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Theme image decoding
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"
#include "CUxImage.hpp"

class CCachedImage
{
public:
    CCachedImage() : uResId(0) { }

    UINT     uResId;
    CUxImage image;

private:
    CCachedImage(const CCachedImage&);
    CCachedImage& operator=(const CCachedImage&);
};

class CImageCache
{
public:
    CUxImage* GetOrDecode(UINT uResId, const void* pvBits, DWORD cbBits);

private:
    CArray<CCachedImage> m_images;
};
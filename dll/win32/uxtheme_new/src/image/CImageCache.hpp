/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Theme image decoding
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"
#include "CUxImage.hpp"

class CImageCache
{
public:
    CImageCache()
    {
        InitializeCriticalSection(&m_lock);
    }

    ~CImageCache()
    {
        for (int i = 0; i < m_images.GetCount(); i++)
        {
            m_images[i]->~Entry();
            ThemeHeapFree(m_images[i]);
        }
        DeleteCriticalSection(&m_lock);
    }

    CUxImage* GetOrDecode(
        _In_ UINT uResId,
        _In_ const void* pvBits,
        _In_ DWORD cbBits);

private:
    struct Entry
    {
        const void* Data;
        UINT Id;
        CUxImage Image;
    };

    CRITICAL_SECTION m_lock;
    CArray<Entry*> m_images;
};

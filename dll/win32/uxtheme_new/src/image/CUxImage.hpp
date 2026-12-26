/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Theme image decoding
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"
#include "Png.hpp"

class CUxImage
{
public:
    CUxImage() : m_pb(NULL), m_cx(0), m_cy(0), m_hasAlphaChannel(false), m_hasTranslucentPixels(false), m_hasInvisiblePixels(false) { }
    ~CUxImage() { Free(); }

    void Free()
    {
        ThemeHeapFree(m_pb);
        m_pb = NULL;
        m_cx = 0;
        m_cy = 0;
    }

    bool  IsValid() const { return m_pb != NULL && m_cx > 0 && m_cy > 0; }
    int   Width() const { return m_cx; }
    int   Height() const { return m_cy; }
    bool  HasAlphaChannel() const { return m_hasAlphaChannel; }
    bool  HasTranslucentPixels() const { return m_hasTranslucentPixels; }
    bool  HasInvisiblePixels() const { return m_hasInvisiblePixels; }
    bool  IsOpaque() const
    {
        if (!m_hasAlphaChannel)
            return true;
        else if (m_hasTranslucentPixels)
            return false;
        else if (m_hasInvisiblePixels)
            return false;
        else
            return true;
    }
    BYTE* Bits() { return m_pb; }
    const BYTE* Bits() const { return m_pb; }
    int   Stride() const { return m_cx * 4; }

    HRESULT Create(int cx, int cy);
    HRESULT Decode(const void* pvBits, DWORD cbBits);

    void Attach(BYTE* pb, int cx, int cy)
    {
        Free();
        m_pb = pb;
        m_cx = cx;
        m_cy = cy;
    }

private:
    CUxImage(const CUxImage&);
    CUxImage& operator=(const CUxImage&);

    BYTE* m_pb;
    int   m_cx;
    int   m_cy;
    bool  m_hasAlphaChannel;
    bool  m_hasTranslucentPixels;
    bool  m_hasInvisiblePixels;

    HRESULT DecodeFromPackedDib(const void* pvBits);
    HRESULT DecodeWithGdiPlus(const void* pvBits, DWORD cbBits);
    HRESULT DecodeFromPng(const void* pvBits, DWORD cbBits);
    void StorePngPixels(const PNG_HEADER* Header, const BYTE* pb, ULONG RowBytes);
};

HRESULT UxDecodeImage(const void* pvBits, DWORD cbBits, CUxImage* pOut);
void UxDecodeTerm(void);

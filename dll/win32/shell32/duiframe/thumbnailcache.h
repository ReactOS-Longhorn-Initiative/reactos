/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Shell thumbnail cache and shared bitmap interfaces
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <thumbcache.h>
#include "../shresdef.h"

struct IFrameWorkItem;

struct Thumbnail
{
    HBITMAP Bitmap;
    WTS_THUMBNAILID Id;
    WTS_CACHEFLAGS Flags;
    WTS_ALPHATYPE Alpha;
    SIZE Original;
};

HRESULT
ReadShellThumbnail(
    _In_opt_ IShellItem *Item,
    _In_ UINT Edge,
    _In_ WTS_FLAGS Flags,
    _In_opt_ IFrameWorkItem *Work,
    _Inout_ Thumbnail &Image);

bool
LoadThumbnail(
    _In_ UINT Edge,
    _In_ WTS_FLAGS Flags,
    _Inout_ Thumbnail &Image);

bool
SaveThumbnail(
    _In_ UINT Edge,
    _In_ const Thumbnail &Image);

class CSharedBitmap :
    public CComCoClass<CSharedBitmap, &CLSID_SharedBitmap>,
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public ISharedBitmap
{
    HBITMAP m_Bitmap = NULL;
    WTS_ALPHATYPE m_Alpha = WTSAT_UNKNOWN;
    SIZE m_Size = {};

public:
    DECLARE_REGISTRY_RESOURCEID(IDR_SHAREDBITMAP)
    DECLARE_NOT_AGGREGATABLE(CSharedBitmap)

    BEGIN_COM_MAP(CSharedBitmap)
        COM_INTERFACE_ENTRY_IID(IID_ISharedBitmap, ISharedBitmap)
    END_COM_MAP()

    ~CSharedBitmap();

    STDMETHOD(GetSharedBitmap)(_Out_ HBITMAP *Bitmap) override;
    STDMETHOD(GetSize)(_Out_ SIZE *Size) override;
    STDMETHOD(GetFormat)(_Out_ WTS_ALPHATYPE *Alpha) override;
    STDMETHOD(InitializeBitmap)(_In_ HBITMAP Bitmap, _In_ WTS_ALPHATYPE Alpha) override;
    STDMETHOD(Detach)(_Out_ HBITMAP *Bitmap) override;
};

class CThumbnailCache :
    public CComCoClass<CThumbnailCache, &CLSID_LocalThumbnailCache>,
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IThumbnailCache
{
public:
    DECLARE_REGISTRY_RESOURCEID(IDR_THUMBNAILCACHE)
    DECLARE_NOT_AGGREGATABLE(CThumbnailCache)

    BEGIN_COM_MAP(CThumbnailCache)
        COM_INTERFACE_ENTRY_IID(IID_IThumbnailCache, IThumbnailCache)
    END_COM_MAP()

    STDMETHOD(GetThumbnail)(
        _In_ IShellItem *Item,
        _In_ UINT Edge,
        _In_ WTS_FLAGS Flags,
        _COM_Outptr_opt_ ISharedBitmap **Bitmap,
        _Out_opt_ WTS_CACHEFLAGS *CacheFlags,
        _Out_opt_ WTS_THUMBNAILID *Id) override;

    STDMETHOD(GetThumbnailByID)(
        _In_ WTS_THUMBNAILID Id,
        _In_ UINT Edge,
        _COM_Outptr_opt_ ISharedBitmap **Bitmap,
        _Out_opt_ WTS_CACHEFLAGS *CacheFlags) override;
};

/*
 * PROJECT:     ReactOS SDK
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Private classes and interfaces of explorerframe.dll
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <shtypes.h>

DEFINE_GUID(CLSID_DockPropertyBag,
            0x4AF4A5FC, 0x912A, 0x11D1, 0xB9, 0x45, 0x00, 0xA0, 0xC9, 0x03, 0x12, 0xE1);
DEFINE_GUID(IID_IDockPropertySeed,
            0x4AF4A5FA, 0x912A, 0x11D1, 0xB9, 0x45, 0x00, 0xA0, 0xC9, 0x03, 0x12, 0xE1);
DEFINE_GUID(CLSID_FolderWindowHost,
            0x93A56381, 0xE0CD, 0x485A, 0xB6, 0x0E, 0x67, 0x81, 0x9E, 0x12, 0xF8, 0x1B);
/* The host answers both IDs with the same methods */
DEFINE_GUID(IID_IFolderWindowHost,
            0x489E9453, 0x869B, 0x4BCC, 0xA1, 0xC7, 0x48, 0xB5, 0x28, 0x5F, 0xD9, 0xD8);
DEFINE_GUID(IID_IFolderWindowHostEx,
            0x50A87BAA, 0x5F79, 0x4C31, 0xB6, 0xB3, 0x28, 0xF6, 0xF2, 0xD0, 0x97, 0xE6);

/* Flags for IFolderWindowHost */
#define FWH_SELECT_ITEM     0x00000004
#define FWH_EXPLORE         0x00000008
#define FWH_EXPAND          0x00000010

#ifdef __cplusplus

/* The interface and method names are ours, only the layout has to match Windows */

/** Fills a docking bar property bag, which is read only through IPropertyBag */
struct DECLSPEC_NOVTABLE IDockPropertySeed : public IUnknown
{
    STDMETHOD(SetValue)(
        _In_ int Index,
        _In_ DWORD Value) PURE;
};

/** Opens folder windows in the calling process */
struct DECLSPEC_NOVTABLE IFolderWindowHost : public IUnknown
{
    STDMETHOD(OpenAtPoint)(
        _In_ PCIDLIST_ABSOLUTE Folder,
        _In_ DWORD Flags,
        _In_ POINT Position,
        _In_ int ShowCommand) PURE;
    STDMETHOD(OpenAtRect)(
        _In_ PCIDLIST_ABSOLUTE Folder,
        _In_ DWORD Flags,
        _In_ const RECT *Bounds,
        _In_ int ShowCommand) PURE;
};

#endif /* __cplusplus */

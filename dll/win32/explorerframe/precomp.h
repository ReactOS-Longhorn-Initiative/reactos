/*
 * PROJECT:     ReactOS ExplorerFrame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared declarations
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <new>

#include <windef.h>
#include <winbase.h>
#include <ole2.h>
#include <ocidl.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <explorerframe_undoc.h>

#include "comobject.h"

/** Creates an object and returns the requested interface */
typedef HRESULT (WINAPI *PFN_CREATE_OBJECT)(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object);

HRESULT
WINAPI
CreateDockPropertyBag(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object);

HRESULT
WINAPI
CreateFolderWindowHost(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object);

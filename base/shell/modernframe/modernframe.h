/*
 * PROJECT:     ReactOS Modern Frame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared declarations
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <windef.h>
#include <winbase.h>
#include <winuser.h>
#include <ole2.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <explorerframe_undoc.h>

#include "resource.h"

/** Creates an object straight from the loaded explorerframe, without the registry */
HRESULT
WINAPI
CreateFrameObject(
    _In_ REFCLSID Clsid,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object);

/** Opens a folder window and returns after the last window of the process is gone */
HRESULT
WINAPI
RunFrame(
    _In_ PCIDLIST_ABSOLUTE Folder,
    _In_ int ShowCommand);

/** Shows the tree control in a plain window and returns after it is closed */
HRESULT
WINAPI
RunTree(
    _In_ PCIDLIST_ABSOLUTE Folder,
    _In_ int ShowCommand);

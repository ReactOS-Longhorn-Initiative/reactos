/*
 * PROJECT:     ReactOS ExplorerFrame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Exports that are not implemented yet
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

/** @unimplemented */
EXTERN_C
BOOL
WINAPI
WinList_Init(VOID)
{
    return FALSE;
}

/** @unimplemented */
EXTERN_C
HRESULT
WINAPI
WinList_Terminate(VOID)
{
    return E_NOTIMPL;
}

/** @unimplemented */
EXTERN_C
HRESULT
WINAPI
SHGetNavigateTarget(
    _In_ IShellFolder *Folder,
    _In_ PCUITEMID_CHILD Item,
    _Outptr_ PIDLIST_ABSOLUTE *Target,
    _Inout_opt_ DWORD *Attributes)
{
    return E_NOTIMPL;
}

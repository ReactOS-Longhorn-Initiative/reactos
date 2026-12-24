/*
 * PROJECT:     ReactOS SDK
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     User mode access to WMI data blocks
 */

#ifndef _WMIUM_
#define _WMIUM_

#include <wmistr.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef WMIAPI
#define WMIAPI __stdcall
#endif

typedef PVOID WMIHANDLE, *PWMIHANDLE;

ULONG
WMIAPI
WmiOpenBlock(
    _In_ GUID *Guid,
    _In_ ULONG DesiredAccess,
    _Out_ WMIHANDLE *DataBlockHandle);

ULONG
WMIAPI
WmiCloseBlock(
    _In_ WMIHANDLE DataBlockHandle);

ULONG
WMIAPI
WmiQueryAllDataA(
    _In_ WMIHANDLE DataBlockHandle,
    _Inout_ ULONG *BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer);

ULONG
WMIAPI
WmiQueryAllDataW(
    _In_ WMIHANDLE DataBlockHandle,
    _Inout_ ULONG *BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer);

ULONG
WMIAPI
WmiQuerySingleInstanceA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCSTR InstanceName,
    _Inout_ ULONG *BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer);

ULONG
WMIAPI
WmiQuerySingleInstanceW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCWSTR InstanceName,
    _Inout_ ULONG *BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer);

ULONG
WMIAPI
WmiSetSingleInstanceA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCSTR InstanceName,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer);

ULONG
WMIAPI
WmiSetSingleInstanceW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCWSTR InstanceName,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer);

ULONG
WMIAPI
WmiSetSingleItemA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCSTR InstanceName,
    _In_ ULONG DataItemId,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer);

ULONG
WMIAPI
WmiSetSingleItemW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCWSTR InstanceName,
    _In_ ULONG DataItemId,
    _In_ ULONG Version,
    _In_ ULONG ValueBufferSize,
    _In_reads_bytes_(ValueBufferSize) PVOID ValueBuffer);

ULONG
WMIAPI
WmiExecuteMethodA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCSTR InstanceName,
    _In_ ULONG MethodId,
    _In_ ULONG InputSize,
    _In_reads_bytes_opt_(InputSize) PVOID InputBuffer,
    _Inout_opt_ ULONG *OutputSize,
    _Out_writes_bytes_opt_(*OutputSize) PVOID OutputBuffer);

ULONG
WMIAPI
WmiExecuteMethodW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ PCWSTR InstanceName,
    _In_ ULONG MethodId,
    _In_ ULONG InputSize,
    _In_reads_bytes_opt_(InputSize) PVOID InputBuffer,
    _Inout_opt_ ULONG *OutputSize,
    _Out_writes_bytes_opt_(*OutputSize) PVOID OutputBuffer);

#ifdef UNICODE
#define WmiQueryAllData WmiQueryAllDataW
#define WmiQuerySingleInstance WmiQuerySingleInstanceW
#define WmiSetSingleInstance WmiSetSingleInstanceW
#define WmiSetSingleItem WmiSetSingleItemW
#define WmiExecuteMethod WmiExecuteMethodW
#else
#define WmiQueryAllData WmiQueryAllDataA
#define WmiQuerySingleInstance WmiQuerySingleInstanceA
#define WmiSetSingleInstance WmiSetSingleInstanceA
#define WmiSetSingleItem WmiSetSingleItemA
#define WmiExecuteMethod WmiExecuteMethodA
#endif

#ifdef __cplusplus
}
#endif

#endif /* _WMIUM_ */

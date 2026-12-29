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

typedef PVOID WMIHANDLE, *PWMIHANDLE, MOFHANDLE, *PMOFHANDLE;

typedef void
(WINAPI *NOTIFICATIONCALLBACK)(
    PWNODE_HEADER Wnode,
    UINT_PTR NotificationContext);

#define NOTIFICATION_CALLBACK_DIRECT 0x00000004
#define NOTIFICATION_CHECK_ACCESS    0x00000008
#define NOTIFICATION_TRACE_FLAG      0x00010000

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

ULONG
WMIAPI
WmiNotificationRegistrationA(
    _In_ LPGUID Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags);

ULONG
WMIAPI
WmiNotificationRegistrationW(
    _In_ LPGUID Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags);

ULONG
WMIAPI
WmiReceiveNotificationsA(
    _In_ ULONG HandleCount,
    _In_reads_(HandleCount) HANDLE *HandleList,
    _In_ NOTIFICATIONCALLBACK Callback,
    _In_ ULONG_PTR DeliveryContext);

ULONG
WMIAPI
WmiReceiveNotificationsW(
    _In_ ULONG HandleCount,
    _In_reads_(HandleCount) HANDLE *HandleList,
    _In_ NOTIFICATIONCALLBACK Callback,
    _In_ ULONG_PTR DeliveryContext);

ULONG
WMIAPI
WmiQueryAllDataMultipleA(
    _In_reads_(HandleCount) WMIHANDLE *HandleList,
    _In_ ULONG HandleCount,
    _Inout_ ULONG *BufferSize,
    _Out_writes_bytes_(*BufferSize) PVOID Buffer);

ULONG
WMIAPI
WmiQueryAllDataMultipleW(
    _In_reads_(HandleCount) WMIHANDLE *HandleList,
    _In_ ULONG HandleCount,
    _Inout_ ULONG *BufferSize,
    _Out_writes_bytes_(*BufferSize) PVOID Buffer);

ULONG
WMIAPI
WmiQuerySingleInstanceMultipleA(
    _In_reads_(HandleCount) PWMIHANDLE HandleList,
    _In_reads_(HandleCount) LPCSTR *InstanceNames,
    _In_ ULONG HandleCount,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer);

ULONG
WMIAPI
WmiQuerySingleInstanceMultipleW(
    _In_reads_(HandleCount) PWMIHANDLE HandleList,
    _In_reads_(HandleCount) LPCWSTR *InstanceNames,
    _In_ ULONG HandleCount,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer);

ULONG
WMIAPI
WmiFileHandleToInstanceNameA(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ HANDLE FileHandle,
    _Inout_ ULONG *NumberCharacters,
    _Out_writes_(*NumberCharacters) CHAR *InstanceNames);

ULONG
WMIAPI
WmiFileHandleToInstanceNameW(
    _In_ WMIHANDLE DataBlockHandle,
    _In_ HANDLE FileHandle,
    _Inout_ ULONG *NumberCharacters,
    _Out_writes_(*NumberCharacters) WCHAR *InstanceNames);

ULONG
WMIAPI
WmiDevInstToInstanceNameA(
    _Out_writes_opt_(InstanceNameLength) PSTR InstanceName,
    _In_ ULONG InstanceNameLength,
    _In_ PSTR DevInst,
    _In_ ULONG InstanceIndex);

ULONG
WMIAPI
WmiDevInstToInstanceNameW(
    _Out_writes_opt_(InstanceNameLength) PWSTR InstanceName,
    _In_ ULONG InstanceNameLength,
    _In_ PWSTR DevInst,
    _In_ ULONG InstanceIndex);

/* Has an event for all data blocks that come, go or change */
DEFINE_GUID(GUID_REGISTRATION_CHANGE_NOTIFICATION,
    0xb48d49a1, 0xe777, 0x11d0, 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10);

typedef struct _WMIGUIDINFORMATION
{
    ULONG Size;
    BOOLEAN IsExpensive;
    BOOLEAN IsEventOnly;
} WMIGUIDINFORMATION, *PWMIGUIDINFORMATION;

ULONG
WMIAPI
WmiEnumerateGuids(
    _Out_writes_opt_(*GuidCount) LPGUID GuidList,
    _Inout_ ULONG *GuidCount);

ULONG
WMIAPI
WmiQueryGuidInformation(
    _In_ WMIHANDLE GuidHandle,
    _Out_ PWMIGUIDINFORMATION GuidInfo);

VOID
WMIAPI
WmiFreeBuffer(
    _In_ PVOID Buffer);

/* Have an event for each MOF resource that comes or goes */
DEFINE_GUID(GUID_MOF_RESOURCE_ADDED_NOTIFICATION,
    0xb48d49a2, 0xe777, 0x11d0, 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10);
DEFINE_GUID(GUID_MOF_RESOURCE_REMOVED_NOTIFICATION,
    0xb48d49a3, 0xe777, 0x11d0, 0xa5, 0x0c, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0x10);

typedef struct
{
    LPSTR ImagePath;
    LPSTR ResourceName;
    ULONG ResourceSize;
    PUCHAR ResourceBuffer;
} MOFRESOURCEINFOA, *PMOFRESOURCEINFOA;

typedef struct
{
    LPWSTR ImagePath;
    LPWSTR ResourceName;
    ULONG ResourceSize;
    PUCHAR ResourceBuffer;
} MOFRESOURCEINFOW, *PMOFRESOURCEINFOW;

ULONG
WMIAPI
WmiMofEnumerateResourcesA(
    _In_ MOFHANDLE MofResourceHandle,
    _Out_ ULONG *MofResourceCount,
    _Outptr_result_buffer_(*MofResourceCount) PMOFRESOURCEINFOA *MofResourceInfo);

ULONG
WMIAPI
WmiMofEnumerateResourcesW(
    _In_ MOFHANDLE MofResourceHandle,
    _Out_ ULONG *MofResourceCount,
    _Outptr_result_buffer_(*MofResourceCount) PMOFRESOURCEINFOW *MofResourceInfo);

#ifdef UNICODE
typedef MOFRESOURCEINFOW MOFRESOURCEINFO;
typedef PMOFRESOURCEINFOW PMOFRESOURCEINFO;
#define WmiMofEnumerateResources WmiMofEnumerateResourcesW
#define WmiQueryAllData WmiQueryAllDataW
#define WmiQuerySingleInstance WmiQuerySingleInstanceW
#define WmiSetSingleInstance WmiSetSingleInstanceW
#define WmiSetSingleItem WmiSetSingleItemW
#define WmiExecuteMethod WmiExecuteMethodW
#define WmiNotificationRegistration WmiNotificationRegistrationW
#define WmiReceiveNotifications WmiReceiveNotificationsW
#define WmiQueryAllDataMultiple WmiQueryAllDataMultipleW
#define WmiQuerySingleInstanceMultiple WmiQuerySingleInstanceMultipleW
#define WmiFileHandleToInstanceName WmiFileHandleToInstanceNameW
#define WmiDevInstToInstanceName WmiDevInstToInstanceNameW
#else
typedef MOFRESOURCEINFOA MOFRESOURCEINFO;
typedef PMOFRESOURCEINFOA PMOFRESOURCEINFO;
#define WmiMofEnumerateResources WmiMofEnumerateResourcesA
#define WmiQueryAllData WmiQueryAllDataA
#define WmiQuerySingleInstance WmiQuerySingleInstanceA
#define WmiSetSingleInstance WmiSetSingleInstanceA
#define WmiSetSingleItem WmiSetSingleItemA
#define WmiExecuteMethod WmiExecuteMethodA
#define WmiNotificationRegistration WmiNotificationRegistrationA
#define WmiReceiveNotifications WmiReceiveNotificationsA
#define WmiQueryAllDataMultiple WmiQueryAllDataMultipleA
#define WmiQuerySingleInstanceMultiple WmiQuerySingleInstanceMultipleA
#define WmiFileHandleToInstanceName WmiFileHandleToInstanceNameA
#define WmiDevInstToInstanceName WmiDevInstToInstanceNameA
#endif

#ifdef __cplusplus
}
#endif

#endif /* _WMIUM_ */

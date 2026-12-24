
#pragma once

extern POBJECT_TYPE WmipGuidObjectType;
extern PDEVICE_OBJECT WmipDataDevice;

#define TAG_WMI_PROVIDER 'PimW'

/* Set in the action when a kernel component registers a callback instead of a device */
#define WMIP_ACTION_CALLBACK 0x80000000

#define GUID_STRING_LENGTH 36

/* \WmiGuid\ followed by the GUID string */
#define WMI_GUID_OBJECT_NAME_LENGTH (sizeof("\\WmiGuid\\") - 1 + GUID_STRING_LENGTH)

typedef struct _WMIP_IRP_CONTEXT
{
    LIST_ENTRY GuidObjectListHead;
} WMIP_IRP_CONTEXT, *PWMIP_IRP_CONTEXT;

typedef struct _WMIP_GUID_OBJECT
{
    KEVENT Event;
    GUID Guid;
    PIRP Irp;
    LIST_ENTRY IrpLink;
} WMIP_GUID_OBJECT, *PWMIP_GUID_OBJECT;

typedef struct _WMIP_PROVIDER
{
    LIST_ENTRY ListEntry;
    PDEVICE_OBJECT DeviceObject;
    ULONG ProviderId;
    BOOLEAN IsCallback;
    BOOLEAN IsBlocked;
} WMIP_PROVIDER, *PWMIP_PROVIDER;


_Function_class_(DRIVER_INITIALIZE)
_IRQL_requires_same_
NTSTATUS
NTAPI
WmipDriverEntry(
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PUNICODE_STRING RegistryPath);

NTSTATUS
NTAPI
WmipInitializeGuidObjectType(
    VOID);

NTSTATUS
NTAPI
WmipOpenGuid(
    _In_ LPCGUID Guid,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ KPROCESSOR_MODE AccessMode,
    _Out_ PHANDLE OutGuidObjectHandle,
    _Outptr_ PVOID *OutGuidObject);

NTSTATUS
NTAPI
WmipGuidFromObjectName(
    _In_ PCUNICODE_STRING ObjectName,
    _Out_ PGUID Guid);

NTSTATUS
NTAPI
WmipOpenGuidByName(
    _In_ POBJECT_ATTRIBUTES ObjectAttributes,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ KPROCESSOR_MODE AccessMode,
    _Out_ PHANDLE OutGuidObjectHandle,
    _Outptr_ PVOID *OutGuidObject);

NTSTATUS
NTAPI
WmipAttachProvider(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_ BOOLEAN IsCallback);

NTSTATUS
NTAPI
WmipDetachProvider(
    _In_ PDEVICE_OBJECT DeviceObject);

NTSTATUS
NTAPI
WmipBlockProvider(
    _In_ PDEVICE_OBJECT DeviceObject);

NTSTATUS
NTAPI
WmipUpdateProvider(
    _In_ PDEVICE_OBJECT DeviceObject);

BOOLEAN
NTAPI
WmipIsDataBlockServed(
    _In_ LPCGUID Guid);

NTSTATUS
NTAPI
WmipQueryRawSMBiosTables(
    _Inout_ ULONG *InOutBufferSize,
    _Out_opt_ PVOID OutBuffer);


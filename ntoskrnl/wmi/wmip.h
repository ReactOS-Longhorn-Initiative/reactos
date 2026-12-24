
#pragma once

extern POBJECT_TYPE WmipGuidObjectType;
extern PDEVICE_OBJECT WmipDataDevice;

#define TAG_WMI_PROVIDER 'PimW'

/* Room for the answer when a driver is asked for its data blocks */
#define WMIP_REG_INFO_SIZE 0x2000

/* Room for the number or the letters that make an instance name unique, and the terminator */
#define WMIP_NAME_SUFFIX_LENGTH 11

/* A data block registered with one of these can't be queried */
#define WMIP_FLAGS_WITHOUT_DATA (WMIREG_FLAG_EVENT_ONLY_GUID | WMIREG_FLAG_TRACED_GUID)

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

typedef struct _WMIP_DATA_BLOCK
{
    GUID Guid;
    ULONG Flags;
    ULONG InstanceCount;

    /* One counted string for each instance. BaseNameLength is 0 if the driver made them up */
    PVOID Names;
    ULONG NamesSize;
    ULONG BaseIndex;
    USHORT BaseNameLength;
} WMIP_DATA_BLOCK, *PWMIP_DATA_BLOCK;

typedef struct _WMIP_PROVIDER
{
    LIST_ENTRY ListEntry;
    PDEVICE_OBJECT DeviceObject;
    ULONG ProviderId;
    BOOLEAN IsCallback;
    BOOLEAN IsBlocked;
    BOOLEAN IsDetached;

    /* The driver has to be asked for its data blocks, for the first time or again */
    BOOLEAN IsStale;
    BOOLEAN IsUpdate;

    /* Held while the driver works on a request */
    EX_RUNDOWN_REF Rundown;

    /* Keeps the data blocks around while a query copies the names */
    FAST_MUTEX DataBlocksLock;
    PWMIP_DATA_BLOCK DataBlocks;
    ULONG DataBlockCount;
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

VOID
NTAPI
WmipInitializeProviders(VOID);

VOID
NTAPI
WmipWaitForProviders(VOID);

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

NTSTATUS
NTAPI
WmipSendInstanceRequest(
    _In_ LPCGUID Guid,
    _In_ UCHAR MinorFunction,
    _Inout_updates_bytes_(BufferSize) PVOID Request,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnSize);

BOOLEAN
NTAPI
WmipIsDataBlockProvided(
    _In_ LPCGUID Guid);

NTSTATUS
NTAPI
WmipQueryProviders(
    _In_ LPCGUID Guid,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_to_opt_(*BufferSize, *BufferSize) PVOID Buffer);

NTSTATUS
NTAPI
WmipHandleSMBiosRequest(
    _In_ PIO_STACK_LOCATION IoStack,
    _Out_ PULONG_PTR Information);


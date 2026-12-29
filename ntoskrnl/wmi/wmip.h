
#pragma once

#include <wmiioctl.h>

extern POBJECT_TYPE WmipGuidObjectType;
extern PDEVICE_OBJECT WmipDataDevice;

#define TAG_WMI_PROVIDER 'PimW'

/* Room for the answer when a driver is asked for its data blocks */
#define WMIP_REG_INFO_SIZE 0x2000

/* Room for the number or the letters that make an instance name unique, and the terminator */
#define WMIP_NAME_SUFFIX_LENGTH 11

/* A data block registered with one of these can't be queried */
#define WMIP_FLAGS_WITHOUT_DATA (WMIREG_FLAG_EVENT_ONLY_GUID | WMIREG_FLAG_TRACED_GUID)

/* These belong to event tracing and have no events of their own */
#define WMIP_FLAGS_WITHOUT_EVENTS (WMIREG_FLAG_TRACE_CONTROL_GUID | WMIREG_FLAG_TRACED_GUID)

/* Set in the action when a kernel component registers a callback instead of a device */
#define WMIP_ACTION_CALLBACK 0x80000000

/* What happened to the data blocks in a registration change event */
#define WMIP_CHANGE_ADDED 1
#define WMIP_CHANGE_REMOVED 2
#define WMIP_CHANGE_UPDATED 4

/* Gets the same requests as a device, but as a function call */
typedef
NTSTATUS
(NTAPI *PWMIP_PROVIDER_CALLBACK)(
    _In_ UCHAR MinorFunction,
    _In_opt_ PVOID DataPath,
    _In_ ULONG BufferSize,
    _Inout_updates_bytes_(BufferSize) PVOID Buffer,
    _In_ PVOID Context,
    _Out_ PULONG ReturnSize);

#define GUID_STRING_LENGTH 36

/* \WmiGuid\ followed by the GUID string */
#define WMI_GUID_OBJECT_NAME_LENGTH (sizeof("\\WmiGuid\\") - 1 + GUID_STRING_LENGTH)

typedef struct _WMIP_IRP_CONTEXT
{
    LIST_ENTRY GuidObjectListHead;
} WMIP_IRP_CONTEXT, *PWMIP_IRP_CONTEXT;

/* The events that wait for user mode, each one is aligned to 8 bytes */
typedef struct _WMIP_EVENT_QUEUE
{
    PUCHAR Buffer;
    ULONG Size;
    ULONG Used;
    ULONG ReadOffset;
    ULONG LostCount;
} WMIP_EVENT_QUEUE, *PWMIP_EVENT_QUEUE;

typedef struct _WMIP_GUID_OBJECT
{
    KEVENT Event;
    GUID Guid;
    PIRP Irp;
    LIST_ENTRY IrpLink;

    /* Links objects that were opened for queries, or the ones for events */
    LIST_ENTRY ListenerLink;
    BOOLEAN IsReader;

    /* The object registers a trace provider and gets told when a session turns it on or off */
    BOOLEAN IsTraceProvider;
    ULONG64 ProviderCookie;
    ULONG ProcessId;

    /* Only used if the object was opened for events */
    BOOLEAN IsKernelObject;
    WMI_NOTIFICATION_CALLBACK Callback;
    PVOID CallbackContext;
    WMIP_EVENT_QUEUE Events;
} WMIP_GUID_OBJECT, *PWMIP_GUID_OBJECT;

typedef struct _WMIP_DATA_BLOCK
{
    GUID Guid;
    ULONG Flags;
    ULONG InstanceCount;
    BOOLEAN HasEventsOn;
    BOOLEAN IsCollecting;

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
WmipCheckProcessAccess(
    _In_ LPCGUID Guid,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PEPROCESS Process);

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

VOID
NTAPI
WmipControlProviders(
    _In_ LPCGUID Guid,
    _In_ BOOLEAN IsCollection,
    _In_ BOOLEAN Enable);

BOOLEAN
NTAPI
WmipIsKernelTraceProvider(
    _In_ LPCGUID Guid);

VOID
NTAPI
WmipControlTraceProviders(
    _In_ LPCGUID Guid,
    _In_ TRACEHANDLE TraceHandle,
    _In_ BOOLEAN Enable);

PWNODE_HEADER
NTAPI
WmipQueryReferencedEvent(
    _In_ PWNODE_EVENT_REFERENCE Reference);

PWNODE_HEADER
NTAPI
WmipAddEventNames(
    _Inout_ PWNODE_HEADER Event);

VOID
NTAPI
WmipInitializeEvents(VOID);

VOID
NTAPI
WmipLockEventControl(VOID);

VOID
NTAPI
WmipUnlockEventControl(VOID);

BOOLEAN
NTAPI
WmipHasListener(
    _In_ LPCGUID Guid,
    _In_ BOOLEAN IsReader);

VOID
NTAPI
WmipAttachReader(
    _Inout_ PWMIP_GUID_OBJECT GuidObject);

VOID
NTAPI
WmipAttachListener(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ BOOLEAN IsKernelObject);

TRACEHANDLE
NTAPI
WmipAttachTraceProvider(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ ULONG64 Cookie);

BOOLEAN
NTAPI
WmipIsTraceProvider(
    _In_ LPCGUID Guid);

BOOLEAN
NTAPI
WmipSendTraceNode(
    _Inout_ PWNODE_HEADER Wnode,
    _In_ BOOLEAN IsForProviders);

VOID
NTAPI
WmipDetachListener(
    _Inout_ PWMIP_GUID_OBJECT GuidObject);

VOID
NTAPI
WmipSetEventCallback(
    _Inout_ PWMIP_GUID_OBJECT GuidObject,
    _In_ WMI_NOTIFICATION_CALLBACK Callback,
    _In_opt_ PVOID Context);

NTSTATUS
NTAPI
WmipWaitForEvents(
    _Inout_ PIRP Irp,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength);

_IRQL_requires_max_(DISPATCH_LEVEL)
NTSTATUS
NTAPI
WmipAddPendingEvent(
    _In_ PWNODE_HEADER Wnode);

BOOLEAN
NTAPI
WmipIsDataBlockProvided(
    _In_ LPCGUID Guid,
    _In_ ULONG IgnoredFlags);

BOOLEAN
NTAPI
WmipIsDataBlockExpensive(
    _In_ LPCGUID Guid);

VOID
NTAPI
WmipAddGuidToList(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount,
    _In_ LPCGUID Guid);

VOID
NTAPI
WmipListProvidedGuids(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount);

VOID
NTAPI
WmipListOpenGuids(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount);

NTSTATUS
NTAPI
WmipQueryProviders(
    _In_ LPCGUID Guid,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_to_opt_(*BufferSize, *BufferSize) PVOID Buffer);

VOID
NTAPI
WmipInitializeMofSources(VOID);

VOID
NTAPI
WmipAddMofSource(
    _In_ PWMIP_PROVIDER Provider,
    _In_ PCUNICODE_STRING RegistryPath,
    _In_ PCUNICODE_STRING ResourceName);

VOID
NTAPI
WmipRemoveMofSources(
    _In_ PWMIP_PROVIDER Provider);

NTSTATUS
NTAPI
WmipListMofSources(
    _Out_writes_bytes_(*OutputLength) PWMI_MOF_SOURCES List,
    _Inout_ PULONG OutputLength);

NTSTATUS
NTAPI
WmipHandleSMBiosRequest(
    _In_ PIO_STACK_LOCATION IoStack,
    _Out_ PULONG_PTR Information);

NTSTATUS
NTAPI
WmipFindDeviceInstance(
    _In_ LPCGUID Guid,
    _In_ PDEVICE_OBJECT PhysicalDeviceObject,
    _Outptr_ PUNICODE_STRING *DevicePath,
    _Out_ PULONG BaseIndex);

NTSTATUS
NTAPI
WmipGetFileDevice(
    _In_ HANDLE FileHandle,
    _In_ KPROCESSOR_MODE AccessMode,
    _Outptr_ PDEVICE_OBJECT *PhysicalDeviceObject);

NTSTATUS
NTAPI
WmipQueryMultiple(
    _In_reads_(ObjectCount) PVOID *Objects,
    _In_reads_opt_(ObjectCount) PUNICODE_STRING InstanceNames,
    _In_ ULONG ObjectCount,
    _Inout_ PULONG BufferSize,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer);

/*
 * PROJECT:         ReactOS Kernel
 * LICENSE:         GPL - See COPYING in the top level directory
 * FILE:            ntoskrnl/wmi/guidobj.c
 * PURPOSE:         I/O Windows Management Instrumentation (WMI) Support
 * PROGRAMMERS:     Timo Kreuzer (timo.kreuzer@reactos.org)
 */

/* INCLUDES *****************************************************************/

#include <ntoskrnl.h>
#include <wmistr.h>
#include "wmip.h"

#define NDEBUG
#include <debug.h>


/* GLOBALS ******************************************************************/

POBJECT_TYPE WmipGuidObjectType;
GENERIC_MAPPING WmipGuidAccessMapping =
{
    WMIGUID_QUERY,
    WMIGUID_SET,
    WMIGUID_EXECUTE,
    WMIGUID_ALL_ACCESS
};

/* Used for data blocks without a security descriptor in the registry */
static SECURITY_DESCRIPTOR DefaultDescriptor;
static SECURITY_SUBJECT_CONTEXT SystemContext;


/* FUNCTIONS *****************************************************************/

/**
 * @brief Writes a GUID the way it is used in object names and in the registry.
 */
static
NTSTATUS
WmipFormatGuid(
    _In_ LPCGUID Guid,
    _Out_writes_(GUID_STRING_LENGTH + 1) PWSTR String)
{
    return RtlStringCchPrintfW(String,
                               GUID_STRING_LENGTH + 1,
                               L"%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                               Guid->Data1,
                               Guid->Data2,
                               Guid->Data3,
                               Guid->Data4[0],
                               Guid->Data4[1],
                               Guid->Data4[2],
                               Guid->Data4[3],
                               Guid->Data4[4],
                               Guid->Data4[5],
                               Guid->Data4[6],
                               Guid->Data4[7]);
}

/**
 * @brief Stores the security descriptor of an object, so it also applies to later ones.
 */
static
NTSTATUS
WmipSaveSecurity(
    _In_ PWMIP_GUID_OBJECT GuidObject)
{
    POBJECT_HEADER ObjectHeader = OBJECT_TO_OBJECT_HEADER(GuidObject);
    WCHAR GuidString[GUID_STRING_LENGTH + 1];
    SECURITY_INFORMATION Information;
    PSECURITY_DESCRIPTOR Descriptor;
    ULONG Size = 1024;
    NTSTATUS Status;

    for (;;)
    {
        Descriptor = ExAllocatePoolWithTag(PagedPool, Size, TAG_WMI_PROVIDER);
        if (!Descriptor)
            return STATUS_INSUFFICIENT_RESOURCES;

        Information = OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION |
                      DACL_SECURITY_INFORMATION | SACL_SECURITY_INFORMATION;
        Status = ObQuerySecurityDescriptorInfo(GuidObject,
                                               &Information,
                                               Descriptor,
                                               &Size,
                                               &ObjectHeader->SecurityDescriptor);
        if (Status != STATUS_BUFFER_TOO_SMALL)
            break;

        ExFreePoolWithTag(Descriptor, TAG_WMI_PROVIDER);
    }

    if (NT_SUCCESS(Status))
        Status = WmipFormatGuid(&GuidObject->Guid, GuidString);
    if (NT_SUCCESS(Status))
    {
        Status = RtlWriteRegistryValue(RTL_REGISTRY_CONTROL,
                                       L"WMI\\Security",
                                       GuidString,
                                       REG_BINARY,
                                       Descriptor,
                                       RtlLengthSecurityDescriptor(Descriptor));
    }

    ExFreePoolWithTag(Descriptor, TAG_WMI_PROVIDER);
    return Status;
}

static RTL_QUERY_REGISTRY_ROUTINE WmipReadSecurityValue;

static
NTSTATUS
NTAPI
WmipReadSecurityValue(
    _In_ PWSTR ValueName,
    _In_ ULONG ValueType,
    _In_ PVOID ValueData,
    _In_ ULONG ValueLength,
    _In_opt_ PVOID Context,
    _In_opt_ PVOID EntryContext)
{
    PSECURITY_DESCRIPTOR *Descriptor = EntryContext;

    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(Context);

    if ((ValueType != REG_BINARY) ||
        !ValueData ||
        !SeValidSecurityDescriptor(ValueLength, ValueData))
    {
        return STATUS_SUCCESS;
    }

    *Descriptor = ExAllocatePoolWithTag(PagedPool, ValueLength, TAG_WMI_PROVIDER);
    if (!*Descriptor)
        return STATUS_INSUFFICIENT_RESOURCES;

    RtlCopyMemory(*Descriptor, ValueData, ValueLength);
    return STATUS_SUCCESS;
}

/**
 * @brief Gives an object the security descriptor of its GUID. The null GUID has the default.
 */
static
NTSTATUS
WmipAssignSecurity(
    _In_ PWMIP_GUID_OBJECT GuidObject)
{
    PSECURITY_DESCRIPTOR GuidDescriptor = NULL, NullDescriptor = NULL, NewDescriptor = NULL;
    RTL_QUERY_REGISTRY_TABLE Values[3] = { { 0 } };
    WCHAR GuidString[GUID_STRING_LENGTH + 1];
    PSECURITY_DESCRIPTOR Descriptor;
    NTSTATUS Status;

    Status = WmipFormatGuid(&GuidObject->Guid, GuidString);
    if (!NT_SUCCESS(Status))
        return Status;

    Values[0].QueryRoutine = WmipReadSecurityValue;
    Values[0].Name = GuidString;
    Values[0].EntryContext = &GuidDescriptor;
    Values[1].QueryRoutine = WmipReadSecurityValue;
    Values[1].Name = L"00000000-0000-0000-0000-000000000000";
    Values[1].EntryContext = &NullDescriptor;

    /* Without the registry, early in the boot, the default has to do */
    RtlQueryRegistryValues(RTL_REGISTRY_CONTROL, L"WMI\\Security", Values, NULL, NULL);

    Descriptor = GuidDescriptor ? GuidDescriptor : NullDescriptor;
    if (!Descriptor)
        Descriptor = &DefaultDescriptor;

    Status = SeAssignSecurity(NULL,
                              Descriptor,
                              &NewDescriptor,
                              FALSE,
                              &SystemContext,
                              &WmipGuidAccessMapping,
                              PagedPool);
    if (NT_SUCCESS(Status))
    {
        Status = ObAssignObjectSecurityDescriptor(GuidObject, NewDescriptor, PagedPool);
        if (!NT_SUCCESS(Status))
            SeDeassignSecurity(&NewDescriptor);
    }

    if (GuidDescriptor)
        ExFreePoolWithTag(GuidDescriptor, TAG_WMI_PROVIDER);
    if (NullDescriptor)
        ExFreePoolWithTag(NullDescriptor, TAG_WMI_PROVIDER);

    return Status;
}

/**
 * @brief Prepares the default: system services and administrators may do everything, users
 * may only register as a trace provider.
 */
static
NTSTATUS
WmipCreateDefaultSecurity(VOID)
{
    const struct
    {
        PSID Sid;
        ACCESS_MASK AccessMask;
    } Entries[] =
    {
        { SeLocalSystemSid, STANDARD_RIGHTS_ALL | SPECIFIC_RIGHTS_ALL },
        { SeAliasUsersSid, TRACELOG_REGISTER_GUIDS },
        { SeAliasAdminsSid, STANDARD_RIGHTS_ALL | SPECIFIC_RIGHTS_ALL | ACCESS_SYSTEM_SECURITY },
        { SeLocalServiceSid, STANDARD_RIGHTS_ALL | SPECIFIC_RIGHTS_ALL },
        { SeNetworkServiceSid, STANDARD_RIGHTS_ALL | SPECIFIC_RIGHTS_ALL }
    };
    ULONG Size = sizeof(ACL), i;
    NTSTATUS Status;
    PACL Dacl;

    for (i = 0; i < RTL_NUMBER_OF(Entries); i++)
        Size += FIELD_OFFSET(ACCESS_ALLOWED_ACE, SidStart) + RtlLengthSid(Entries[i].Sid);

    Dacl = ExAllocatePoolWithTag(PagedPool, Size, TAG_WMI_PROVIDER);
    if (!Dacl)
        return STATUS_INSUFFICIENT_RESOURCES;

    Status = RtlCreateAcl(Dacl, Size, ACL_REVISION);
    for (i = 0; NT_SUCCESS(Status) && (i < RTL_NUMBER_OF(Entries)); i++)
    {
        Status = RtlAddAccessAllowedAce(Dacl,
                                        ACL_REVISION,
                                        Entries[i].AccessMask,
                                        Entries[i].Sid);
    }

    if (NT_SUCCESS(Status))
        Status = RtlCreateSecurityDescriptor(&DefaultDescriptor, SECURITY_DESCRIPTOR_REVISION);
    if (NT_SUCCESS(Status))
        Status = RtlSetDaclSecurityDescriptor(&DefaultDescriptor, TRUE, Dacl, FALSE);
    if (NT_SUCCESS(Status))
        Status = RtlSetOwnerSecurityDescriptor(&DefaultDescriptor, SeAliasAdminsSid, FALSE);
    if (NT_SUCCESS(Status))
        Status = RtlSetGroupSecurityDescriptor(&DefaultDescriptor, SeAliasAdminsSid, FALSE);

    if (!NT_SUCCESS(Status))
    {
        ExFreePoolWithTag(Dacl, TAG_WMI_PROVIDER);
        return Status;
    }

    /* Whoever opens a data block doesn't become its owner */
    SeCaptureSubjectContext(&SystemContext);
    return STATUS_SUCCESS;
}

NTSTATUS
NTAPI
WmipGuidObjectSecurity(
    _In_ PVOID Object,
    _In_ SECURITY_OPERATION_CODE OperationType,
    _In_ PSECURITY_INFORMATION SecurityInformation,
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _Inout_ PULONG CapturedLength,
    _Inout_ PSECURITY_DESCRIPTOR *ObjectSecurityDescriptor,
    _In_ POOL_TYPE PoolType,
    _In_ PGENERIC_MAPPING GenericMapping,
    _In_ KPROCESSOR_MODE AccessMode)
{
    NTSTATUS Status;

    PAGED_CODE();

    ASSERT((PoolType == PagedPool) || (PoolType == NonPagedPool));
    ASSERT((OperationType == QuerySecurityDescriptor) ||
           (OperationType == SetSecurityDescriptor) ||
           (OperationType == AssignSecurityDescriptor) ||
           (OperationType == DeleteSecurityDescriptor));

    if (OperationType == QuerySecurityDescriptor)
    {
        return ObQuerySecurityDescriptorInfo(Object,
                                             SecurityInformation,
                                             SecurityDescriptor,
                                             CapturedLength,
                                             ObjectSecurityDescriptor);
    }
    else if (OperationType == SetSecurityDescriptor)
    {
        Status = ObSetSecurityDescriptorInfo(Object,
                                             SecurityInformation,
                                             SecurityDescriptor,
                                             ObjectSecurityDescriptor,
                                             PoolType,
                                             GenericMapping);
        if (!NT_SUCCESS(Status))
            return Status;

        return WmipSaveSecurity(Object);
    }
    else if (OperationType == AssignSecurityDescriptor)
    {
        ObAssignObjectSecurityDescriptor(Object, SecurityDescriptor, PoolType);
        return STATUS_SUCCESS;
    }
    else if (OperationType == DeleteSecurityDescriptor)
    {
        return ObDeassignSecurity(ObjectSecurityDescriptor);
    }

    ASSERT(FALSE);
    return STATUS_INVALID_PARAMETER;
}

VOID
NTAPI
WmipGuidObjectDelete(
    _In_ PVOID Object)
{
    WmipDetachListener(Object);
}

VOID
NTAPI
WmipGuidObjectClose(
    _In_opt_ PEPROCESS Process,
    _In_ PVOID Object,
    _In_ ACCESS_MASK GrantedAccess,
    _In_ ULONG_PTR ProcessHandleCount,
    _In_ ULONG_PTR SystemHandleCount)
{
    /* For now nothing */
}

NTSTATUS
NTAPI
WmipInitializeGuidObjectType(
    VOID)
{
    static UNICODE_STRING GuidObjectName = RTL_CONSTANT_STRING(L"WmiGuid");
    OBJECT_TYPE_INITIALIZER ObjectTypeInitializer;
    NTSTATUS Status;

    Status = WmipCreateDefaultSecurity();
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WmipCreateDefaultSecurity failed: 0x%lx\n", Status);
        return Status;
    }

    /* Setup the object type initializer */
    RtlZeroMemory(&ObjectTypeInitializer, sizeof(ObjectTypeInitializer));
    ObjectTypeInitializer.Length = sizeof(ObjectTypeInitializer);
    ObjectTypeInitializer.InvalidAttributes = OBJ_OPENLINK;
    ObjectTypeInitializer.GenericMapping = WmipGuidAccessMapping;
    ObjectTypeInitializer.PoolType = NonPagedPool;
    ObjectTypeInitializer.MaintainHandleCount = FALSE;
    ObjectTypeInitializer.ValidAccessMask = STANDARD_RIGHTS_ALL | 0xFFF;
    ObjectTypeInitializer.SecurityRequired = TRUE;
    ObjectTypeInitializer.DefaultNonPagedPoolCharge = sizeof(WMIP_GUID_OBJECT);
    ObjectTypeInitializer.SecurityProcedure = WmipGuidObjectSecurity;
    ObjectTypeInitializer.DeleteProcedure = WmipGuidObjectDelete;
    ObjectTypeInitializer.CloseProcedure = WmipGuidObjectClose;

    /* Create the object type */
    Status = ObCreateObjectType(&GuidObjectName,
                                &ObjectTypeInitializer,
                                0,
                                &WmipGuidObjectType);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("ObCreateObjectType failed: 0x%lx\n", Status);
    }

    return Status;
}

static
NTSTATUS
WmipGUIDFromString(
    _In_ PUNICODE_STRING GuidString,
    _Out_ PGUID Guid)
{
    WCHAR Buffer[GUID_STRING_LENGTH + 2];
    UNICODE_STRING String;

    /* Validate string length */
    if (GuidString->Length != GUID_STRING_LENGTH * sizeof(WCHAR))
    {
        return STATUS_INVALID_PARAMETER;
    }

    /* Copy the string and wrap it in {} */
    RtlCopyMemory(&Buffer[1], GuidString->Buffer, GuidString->Length);
    Buffer[0] = L'{';
    Buffer[GUID_STRING_LENGTH + 1] = L'}';

    String.Buffer = Buffer;
    String.Length = String.MaximumLength = sizeof(Buffer);

    return RtlGUIDFromString(&String, Guid);
}

static
NTSTATUS
WmipAllocateGuidObject(
    _In_ const GUID *Guid,
    _Out_ PWMIP_GUID_OBJECT *OutGuidObject)
{
    OBJECT_ATTRIBUTES ObjectAttributes;
    PWMIP_GUID_OBJECT GuidObject;
    NTSTATUS Status;

    /* Initialize object attributes for an unnamed object */
    InitializeObjectAttributes(&ObjectAttributes,
                               NULL,
                               0,
                               NULL,
                               NULL);

    /* Create the GUID object */
    Status = ObCreateObject(KernelMode,
                            WmipGuidObjectType,
                            &ObjectAttributes,
                            KernelMode,
                            NULL,
                            sizeof(WMIP_GUID_OBJECT),
                            0,
                            0,
                            (PVOID*)&GuidObject);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WMI: failed to create GUID object: 0x%lx\n", Status);
        return Status;
    }

    RtlZeroMemory(GuidObject, sizeof(*GuidObject));
    KeInitializeEvent(&GuidObject->Event, NotificationEvent, FALSE);
    GuidObject->Guid = *Guid;

    Status = WmipAssignSecurity(GuidObject);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("WMI: failed to secure GUID object: 0x%lx\n", Status);
        ObDereferenceObject(GuidObject);
        return Status;
    }

    *OutGuidObject = GuidObject;

    return STATUS_SUCCESS;
}

NTSTATUS
NTAPI
WmipOpenGuid(
    _In_ LPCGUID Guid,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ KPROCESSOR_MODE AccessMode,
    _Out_ PHANDLE OutGuidObjectHandle,
    _Outptr_ PVOID *OutGuidObject)
{
    PWMIP_GUID_OBJECT GuidObject;
    ULONG HandleAttributes;
    NTSTATUS Status;

    /* Create the GUID object */
    Status = WmipAllocateGuidObject(Guid, &GuidObject);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("Failed to create GUID object: 0x%lx\n", Status);
        *OutGuidObject = NULL;
        return Status;
    }

    /* Set handle attributes */
    HandleAttributes = (AccessMode == KernelMode) ? OBJ_KERNEL_HANDLE : 0;

    /* Get a handle for the object */
    Status = ObOpenObjectByPointer(GuidObject,
                                   HandleAttributes,
                                   0,
                                   DesiredAccess,
                                   WmipGuidObjectType,
                                   AccessMode,
                                   OutGuidObjectHandle);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("ObOpenObjectByPointer failed: 0x%lx\n", Status);
        ObDereferenceObject(GuidObject);
        GuidObject = NULL;
    }

    *OutGuidObject = GuidObject;

    return Status;
}

/**
 * @brief Checks if a process, which doesn't have to be the current one, has access to a GUID.
 */
NTSTATUS
NTAPI
WmipCheckProcessAccess(
    _In_ LPCGUID Guid,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PEPROCESS Process)
{
    SECURITY_SUBJECT_CONTEXT SubjectContext;
    PSECURITY_DESCRIPTOR Descriptor;
    PWMIP_GUID_OBJECT GuidObject;
    ACCESS_MASK GrantedAccess;
    BOOLEAN IsAllocated;
    NTSTATUS Status, AccessStatus = STATUS_ACCESS_DENIED;

    Status = WmipAllocateGuidObject(Guid, &GuidObject);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = ObGetObjectSecurity(GuidObject, &Descriptor, &IsAllocated);
    if (NT_SUCCESS(Status))
    {
        SeCaptureSubjectContextEx(NULL, Process, &SubjectContext);
        SeAccessCheck(Descriptor,
                      &SubjectContext,
                      FALSE,
                      DesiredAccess,
                      0,
                      NULL,
                      &WmipGuidAccessMapping,
                      UserMode,
                      &GrantedAccess,
                      &AccessStatus);
        SeReleaseSubjectContext(&SubjectContext);
        ObReleaseObjectSecurity(Descriptor, IsAllocated);
        Status = AccessStatus;
    }

    ObDereferenceObject(GuidObject);
    return Status;
}

NTSTATUS
NTAPI
WmipGuidFromObjectName(
    _In_ PCUNICODE_STRING ObjectName,
    _Out_ PGUID Guid)
{
    static UNICODE_STRING Prefix = RTL_CONSTANT_STRING(L"\\WmiGuid\\");
    UNICODE_STRING GuidString;
    NTSTATUS Status;
    PAGED_CODE();

    /* Check if we have the expected prefix */
    if (!RtlPrefixUnicodeString(&Prefix, ObjectName, FALSE))
    {
        DPRINT1("WMI: Invalid prefix for guid object '%wZ'\n", ObjectName);
        return STATUS_INVALID_PARAMETER;
    }

    /* Extract the GUID string */
    GuidString = *ObjectName;
    GuidString.Buffer += Prefix.Length / sizeof(WCHAR);
    GuidString.Length -= Prefix.Length;

    /* Convert the string into a GUID structure */
    Status = WmipGUIDFromString(&GuidString, Guid);
    if (!NT_SUCCESS(Status))
        DPRINT1("WMI: Invalid uuid format for guid '%wZ'\n", &GuidString);

    return Status;
}

NTSTATUS
NTAPI
WmipOpenGuidByName(
    _In_ POBJECT_ATTRIBUTES ObjectAttributes,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ KPROCESSOR_MODE AccessMode,
    _Out_ PHANDLE OutGuidObjectHandle,
    _Outptr_ PVOID *OutGuidObject)
{
    NTSTATUS Status;
    GUID Guid;
    PAGED_CODE();

    Status = WmipGuidFromObjectName(ObjectAttributes->ObjectName, &Guid);
    if (!NT_SUCCESS(Status))
        return Status;

    return WmipOpenGuid(&Guid,
                        DesiredAccess,
                        AccessMode,
                        OutGuidObjectHandle,
                        OutGuidObject);
}


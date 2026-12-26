#include <ntdll.h>
#include <evntprov.h>
#define NDEBUG
#include <debug.h>

BOOLEAN
NTAPI
EtwEventEnabled(
    _In_ REGHANDLE RegHandle,
    _In_ PCEVENT_DESCRIPTOR EventDescriptor)
{
    UNREFERENCED_PARAMETER(RegHandle);
    UNREFERENCED_PARAMETER(EventDescriptor);

    /* No trace session can enable user mode providers yet. */
    return FALSE;
}

VOID
NTAPI
WinSqmSetDWORD(
    _In_opt_ HANDLE Session,
    _In_ DWORD DataPoint,
    _In_ DWORD Value)
{
    /* ReactOS does not collect SQM data. */
    UNREFERENCED_PARAMETER(Session);
    UNREFERENCED_PARAMETER(DataPoint);
    UNREFERENCED_PARAMETER(Value);
}

/*
 * @unimplemented
 */
void WINAPI WinSqmIncrementDWORD(DWORD unk1, DWORD unk2, DWORD unk3)
{
    DPRINT1("WinSqmIncrementDWORD(%ld, %ld, %ld): stub\n", unk1, unk2, unk3);
}

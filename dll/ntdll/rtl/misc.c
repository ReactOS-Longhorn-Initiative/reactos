#include <ntdll.h>
#define NDEBUG
#include <debug.h>

/*
 * @unimplemented
 */
void WINAPI WinSqmIncrementDWORD(DWORD unk1, DWORD unk2, DWORD unk3)
{
    DPRINT1("WinSqmIncrementDWORD(%ld, %ld, %ld): stub\n", unk1, unk2, unk3);
}
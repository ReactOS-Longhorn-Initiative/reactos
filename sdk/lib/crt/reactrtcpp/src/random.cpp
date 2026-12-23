/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     random_device over the system generator, found at run time
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <random>
#include <rtcpp/throw.h>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>

/* BCryptGenRandom flag that selects the system preferred generator without an algorithm handle */
#define RTCPP_BCRYPT_SYSTEM_RNG 0x00000002

typedef BOOLEAN (WINAPI *PRTCPP_RTL_GEN_RANDOM)(_Out_writes_bytes_(Length) PVOID Buffer, _In_ ULONG Length);
typedef LONG (WINAPI *PRTCPP_BCRYPT_GEN_RANDOM)(_In_opt_ PVOID Algorithm, _Out_writes_bytes_(Length) PUCHAR Buffer, _In_ ULONG Length, _In_ ULONG Flags);

/* Looked up once; racing first callers store the same pointers */
static PRTCPP_RTL_GEN_RANDOM RtcppRtlGenRandom;
static PRTCPP_BCRYPT_GEN_RANDOM RtcppBCryptGenRandom;

static
BOOL
RtcppRandomLookup()
{
    HMODULE Module;

    if (RtcppRtlGenRandom || RtcppBCryptGenRandom)
        return TRUE;

    Module = LoadLibraryW(L"advapi32.dll");
    if (Module)
    {
        PRTCPP_RTL_GEN_RANDOM Routine = reinterpret_cast<PRTCPP_RTL_GEN_RANDOM>(GetProcAddress(Module, "SystemFunction036"));

        if (Routine)
        {
            RtcppRtlGenRandom = Routine;
            return TRUE;
        }
    }

    Module = LoadLibraryW(L"bcrypt.dll");
    if (Module)
    {
        PRTCPP_BCRYPT_GEN_RANDOM Routine = reinterpret_cast<PRTCPP_BCRYPT_GEN_RANDOM>(GetProcAddress(Module, "BCryptGenRandom"));

        if (Routine)
        {
            RtcppBCryptGenRandom = Routine;
            return TRUE;
        }
    }
    return FALSE;
}

static
BOOL
RtcppRandomFill(
    _Out_writes_bytes_(Length) PVOID Buffer,
    _In_ ULONG Length)
{
    if (!RtcppRandomLookup())
        return FALSE;
    if (RtcppRtlGenRandom)
        return RtcppRtlGenRandom(Buffer, Length) ? TRUE : FALSE;
    return RtcppBCryptGenRandom(nullptr, static_cast<PUCHAR>(Buffer), Length, RTCPP_BCRYPT_SYSTEM_RNG) >= 0;
}

void
std::_Rt_random_device_open()
{
    if (!RtcppRandomLookup())
        _Rt_throw_runtime_error("random_device: no system random generator");
}

unsigned int
std::_Rt_random_device_draw()
{
    unsigned int Value;

    if (!RtcppRandomFill(&Value, sizeof(Value)))
        _Rt_throw_runtime_error("random_device: the system random generator failed");
    return Value;
}

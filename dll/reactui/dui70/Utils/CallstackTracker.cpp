/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Debug helper that captures and symbolizes call stacks
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

int const CallstackTracker::STACKDEPTH = 0;
int const CallstackTracker::INITIALSTACKSKIP = 0;
CallstackTracker::IMGHLPFN_LOAD* __ptr32 CallstackTracker::s_ImageHlpFuncList;
int CallstackTracker::s_fInitFailed;
void* CallstackTracker::s_hProcess;
HINSTANCE CallstackTracker::s_hinstImageHlp;
HINSTANCE CallstackTracker::s_hinstNtDll;
API_VERSION* (__stdcall* CallstackTracker::s_pfnImagehlpApiVersionEx)(API_VERSION*);
unsigned short (__stdcall* CallstackTracker::s_pfnRtlCaptureStackBackTrace)(unsigned long,
                                                                           unsigned long,
                                                                           void**,
                                                                           unsigned long*);
int (__stdcall* CallstackTracker::s_pfnSymFromAddr)(void*, DWORD64, DWORD64*, SYMBOL_INFO*);
int (__stdcall* CallstackTracker::s_pfnSymGetModuleInfo64)(void*, DWORD64, IMAGEHLP_MODULE64*);
int (__stdcall* CallstackTracker::s_pfnSymInitialize)(void*, char const*, int);
DWORD64 (__stdcall* CallstackTracker::s_pfnSymLoadModule64)(void*, void*, char const*,
                                                           char const*, DWORD64,
                                                           unsigned long);
unsigned long (__stdcall* CallstackTracker::s_pfnSymSetOptions)(unsigned long);

CallstackTracker::CallstackTracker()
{
}

CallstackTracker::~CallstackTracker()
{
}

CallstackTracker&
CallstackTracker::operator=(
    _In_ CallstackTracker const& Other)
{
    return *this;
}

int
CallstackTracker::CaptureCallstackFrames()
{
    return 0;
}

int
CallstackTracker::EnumCallstackFrames(
    _In_ void (__stdcall* Callback)(char const* ModuleName, char const* SymbolName,
                                    unsigned long Offset, unsigned long Line))
{
    return 0;
}

void
WINAPI
CallstackTracker::Uninit()
{
}

int
WINAPI
CallstackTracker::Init()
{
    return 0;
}

int
WINAPI
CallstackTracker::InitFailed()
{
    return 0;
}

int
WINAPI
CallstackTracker::InitializeDllInfo()
{
    return 0;
}

int
WINAPI
CallstackTracker::InitializeSymbols()
{
    return 0;
}

int
WINAPI
CallstackTracker::IsCorrectImageHlpVersion()
{
    return 0;
}

int
WINAPI
CallstackTracker::DllsLoaded()
{
    return 0;
}

void
CallstackTracker::FillSymbolInfo(
    _Out_ STACK_SYMBOL_INFO* SymbolInfo,
    _In_ DWORD64 Address)
{
}

DWORD64
CallstackTracker::GetModuleBase(
    _In_ void* Process,
    _In_ DWORD64 Address)
{
    return 0;
}

} // namespace DirectUI

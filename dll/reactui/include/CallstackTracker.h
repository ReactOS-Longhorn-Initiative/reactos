/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Debug helper that captures and symbolizes call stacks
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CallstackTracker
{
public:
    CallstackTracker();
    ~CallstackTracker();
    CallstackTracker& operator=(_In_ CallstackTracker const& Other);
    int CaptureCallstackFrames();
    int EnumCallstackFrames(_In_ void (__stdcall* Callback)(char const* ModuleName,
                                                            char const* SymbolName,
                                                            unsigned long Offset,
                                                            unsigned long Line));
    static void __stdcall Uninit();
    static int __stdcall Init();

    struct STACK_SYMBOL_INFO
    {
    };

    struct IMGHLPFN_LOAD
    {
    };

private:
    static int __stdcall InitFailed();
    static int __stdcall InitializeDllInfo();
    static int __stdcall InitializeSymbols();
    static int __stdcall IsCorrectImageHlpVersion();
    static int __stdcall DllsLoaded();
    void FillSymbolInfo(_Out_ STACK_SYMBOL_INFO* SymbolInfo, _In_ DWORD64 Address);
    DWORD64 GetModuleBase(_In_ void* Process, _In_ DWORD64 Address);

    static int const STACKDEPTH;
    static int const INITIALSTACKSKIP;
    static IMGHLPFN_LOAD* __ptr32 s_ImageHlpFuncList;
    static int s_fInitFailed;
    static void* s_hProcess;
    static HINSTANCE s_hinstImageHlp;
    static HINSTANCE s_hinstNtDll;
    static API_VERSION* (__stdcall* s_pfnImagehlpApiVersionEx)(API_VERSION*);
    static unsigned short (__stdcall* s_pfnRtlCaptureStackBackTrace)(unsigned long,
                                                                     unsigned long,
                                                                     void**,
                                                                     unsigned long*);
    static int (__stdcall* s_pfnSymFromAddr)(void*, DWORD64, DWORD64*, SYMBOL_INFO*);
    static int (__stdcall* s_pfnSymGetModuleInfo64)(void*, DWORD64, IMAGEHLP_MODULE64*);
    static int (__stdcall* s_pfnSymInitialize)(void*, char const*, int);
    static DWORD64 (__stdcall* s_pfnSymLoadModule64)(void*, void*, char const*, char const*,
                                                     DWORD64, unsigned long);
    static unsigned long (__stdcall* s_pfnSymSetOptions)(unsigned long);
};

} // namespace DirectUI

/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     exception_ptr, current_exception and rethrow_exception for the MSVC EH ABI
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

/*
 * Two ways to reach the exception being handled:
 *
 * 1. msvcrt.dll on Windows exports __ExceptionPtrCurrentException and friends. When present they are
 *    used as is, keeping their opaque two pointer object inside our block.
 *
 * 2. Otherwise (the ReactOS msvcrt) the exception is rethrown with "throw;" through a C++ frame inside
 *    an SEH filter. That runtime's frame handler writes the active record over the rethrow record, so the
 *    filter sees the object, its ThrowInfo and, on x64, the image base. The object is then copied with the
 *    copy constructor from the ThrowInfo's first CatchableType, and rethrow_exception throws a further copy
 *    built on its own stack, the way the compiler places a thrown object.
 */

#include <exception>
#include <new>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>

#define RTCPP_CXX_EXCEPTION 0xE06D7363UL
#define RTCPP_EH_MAGIC_FIRST 0x19930520UL
#define RTCPP_EH_MAGIC_LAST 0x19930522UL

/* The import address table slot the linker fills for msvcrt's _errno */
#ifdef _M_IX86
extern "C" void *_imp___errno;
#define RTCPP_CRT_IMPORT _imp___errno
#else
extern "C" void *__imp__errno;
#define RTCPP_CRT_IMPORT __imp__errno
#endif

#define RTCPP_CT_SIMPLE_TYPE 0x1
#define RTCPP_CT_VIRTUAL_BASE 0x4

/* ThrowInfo layout: on x64 the fields are offsets from the image base, on x86 plain pointers */
struct RTCPP_THROW_INFO
{
    ULONG Attributes;
    LONG Destructor;
    LONG ForwardCompat;
    LONG CatchableTypes;
};

struct RTCPP_CATCHABLE_ARRAY
{
    LONG Count;
    LONG Types[1];
};

struct RTCPP_CATCHABLE_TYPE
{
    ULONG Properties;
    LONG TypeDescriptor;
    LONG MemberDisplacement;
    LONG VbtableDisplacement;
    LONG VdispDisplacement;
    LONG Size;
    LONG CopyFunction;
};

/* Member functions use thiscall on x86; fastcall with an unused second argument matches it */
#ifdef _M_IX86
typedef void (__fastcall *PRTCPP_COPY)(void *This, void *Unused, const void *Source);
typedef void (__fastcall *PRTCPP_COPY_VBASE)(void *This, void *Unused, const void *Source, int MostDerived);
typedef void (__fastcall *PRTCPP_DESTROY)(void *This, void *Unused);
#else
typedef void (*PRTCPP_COPY)(void *This, const void *Source);
typedef void (*PRTCPP_COPY_VBASE)(void *This, const void *Source, int MostDerived);
typedef void (*PRTCPP_DESTROY)(void *This);
#endif

typedef void (__cdecl *PRTCPP_EP_OBJECT)(void *Pointer);
typedef void (__cdecl *PRTCPP_EP_RETHROW)(const void *Pointer);
typedef bool (__cdecl *PRTCPP_EP_TO_BOOL)(const void *Pointer);

enum RTCPP_EXCEPTION_KIND
{
    RtcppOwnCopy,
    RtcppRuntimeCopy,
    RtcppBadException
};

struct RTCPP_EXCEPTION_BLOCK
{
    volatile LONG References;
    RTCPP_EXCEPTION_KIND Kind;
    void *Object;
    const RTCPP_THROW_INFO *ThrowInfo;
    ULONG_PTR ImageBase;
    HMODULE Module;
    void *Runtime[2];
};

struct RTCPP_CAPTURE
{
    ULONG_PTR Object;
    ULONG_PTR ThrowInfo;
    ULONG_PTR ImageBase;
    BOOLEAN Found;
    BOOLEAN Foreign;
};

namespace
{
    struct RtcppNeverThrown
    {
    };

    /* 0 not probed, 1 absent, 2 present */
    volatile LONG RtcppRuntimeState;
    HMODULE RtcppRuntimeModule;
    PRTCPP_EP_OBJECT RtcppEpCreate;
    PRTCPP_EP_OBJECT RtcppEpDestroy;
    PRTCPP_EP_OBJECT RtcppEpCurrent;
    PRTCPP_EP_RETHROW RtcppEpRethrow;
    PRTCPP_EP_TO_BOOL RtcppEpToBool;

    bool
    RtcppHaveRuntimeApi() noexcept
    {
        LONG State = RtcppRuntimeState;

        if (State == 0)
        {
            HMODULE Module = nullptr;

            /* The import slot for _errno points into the CRT this image links, which also holds its EH support */
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                    static_cast<LPCWSTR>(RTCPP_CRT_IMPORT), &Module))
                Module = nullptr;

            State = 1;
            RtcppRuntimeModule = Module;
            if (Module)
            {
                FARPROC Create = GetProcAddress(Module, "__ExceptionPtrCreate");
                FARPROC Destroy = GetProcAddress(Module, "__ExceptionPtrDestroy");
                FARPROC Current = GetProcAddress(Module, "__ExceptionPtrCurrentException");
                FARPROC Rethrow = GetProcAddress(Module, "__ExceptionPtrRethrow");
                FARPROC ToBool = GetProcAddress(Module, "__ExceptionPtrToBool");

                if (Create && Destroy && Current && Rethrow && ToBool)
                {
                    RtcppEpCreate = reinterpret_cast<PRTCPP_EP_OBJECT>(reinterpret_cast<void *>(Create));
                    RtcppEpDestroy = reinterpret_cast<PRTCPP_EP_OBJECT>(reinterpret_cast<void *>(Destroy));
                    RtcppEpCurrent = reinterpret_cast<PRTCPP_EP_OBJECT>(reinterpret_cast<void *>(Current));
                    RtcppEpRethrow = reinterpret_cast<PRTCPP_EP_RETHROW>(reinterpret_cast<void *>(Rethrow));
                    RtcppEpToBool = reinterpret_cast<PRTCPP_EP_TO_BOOL>(reinterpret_cast<void *>(ToBool));
                    State = 2;
                }
            }
            InterlockedExchange(&RtcppRuntimeState, State);
        }
        return State == 2;
    }

    const void *
    RtcppResolve(
        ULONG_PTR ImageBase,
        LONG Field) noexcept
    {
        if (Field == 0)
            return nullptr;
        return reinterpret_cast<const void *>(ImageBase + static_cast<ULONG>(Field));
    }

    const RTCPP_CATCHABLE_TYPE *
    RtcppExactType(
        const RTCPP_THROW_INFO *Info,
        ULONG_PTR ImageBase) noexcept
    {
        const RTCPP_CATCHABLE_ARRAY *Types = static_cast<const RTCPP_CATCHABLE_ARRAY *>(RtcppResolve(ImageBase, Info->CatchableTypes));

        if (!Types || Types->Count < 1)
            return nullptr;
        return static_cast<const RTCPP_CATCHABLE_TYPE *>(RtcppResolve(ImageBase, Types->Types[0]));
    }

    /* Copy constructs the thrown type at Target; may throw whatever the constructor throws */
    void
    RtcppCopyObject(
        void *Target,
        const void *Source,
        const RTCPP_CATCHABLE_TYPE *Type,
        ULONG_PTR ImageBase)
    {
        const void *Copy = RtcppResolve(ImageBase, Type->CopyFunction);

        if ((Type->Properties & RTCPP_CT_SIMPLE_TYPE) || !Copy)
        {
            memcpy(Target, Source, static_cast<size_t>(Type->Size));
            return;
        }

#ifdef _M_IX86
        if (Type->Properties & RTCPP_CT_VIRTUAL_BASE)
            reinterpret_cast<PRTCPP_COPY_VBASE>(const_cast<void *>(Copy))(Target, nullptr, Source, 1);
        else
            reinterpret_cast<PRTCPP_COPY>(const_cast<void *>(Copy))(Target, nullptr, Source);
#else
        if (Type->Properties & RTCPP_CT_VIRTUAL_BASE)
            reinterpret_cast<PRTCPP_COPY_VBASE>(const_cast<void *>(Copy))(Target, Source, 1);
        else
            reinterpret_cast<PRTCPP_COPY>(const_cast<void *>(Copy))(Target, Source);
#endif
    }

    void
    RtcppDestroyObject(
        void *Object,
        const RTCPP_THROW_INFO *Info,
        ULONG_PTR ImageBase) noexcept
    {
        const void *Destroy = RtcppResolve(ImageBase, Info->Destructor);

        if (!Destroy)
            return;
#ifdef _M_IX86
        reinterpret_cast<PRTCPP_DESTROY>(const_cast<void *>(Destroy))(Object, nullptr);
#else
        reinterpret_cast<PRTCPP_DESTROY>(const_cast<void *>(Destroy))(Object);
#endif
    }

    void *
    RtcppAlign16(
        void *Raw) noexcept
    {
        return reinterpret_cast<void *>((reinterpret_cast<ULONG_PTR>(Raw) + 15) & ~static_cast<ULONG_PTR>(15));
    }

    RTCPP_EXCEPTION_BLOCK *
    RtcppNewBlock(
        RTCPP_EXCEPTION_KIND Kind,
        size_t Extra) noexcept
    {
        RTCPP_EXCEPTION_BLOCK *Block = static_cast<RTCPP_EXCEPTION_BLOCK *>(malloc(sizeof(*Block) + (Extra ? Extra + 15 : 0)));

        if (!Block)
            return nullptr;
        memset(Block, 0, sizeof(*Block));
        Block->References = 1;
        Block->Kind = Kind;
        if (Extra)
            Block->Object = RtcppAlign16(Block + 1);
        return Block;
    }

    /* A shared block standing for bad_exception, used when the real object cannot be copied */
    RTCPP_EXCEPTION_BLOCK RtcppBadExceptionBlock = { 1, RtcppBadException, nullptr, nullptr, 0, nullptr, { nullptr, nullptr } };

    void *
    RtcppBadExceptionPointer() noexcept
    {
        InterlockedIncrement(&RtcppBadExceptionBlock.References);
        return &RtcppBadExceptionBlock;
    }

    void
    RtcppRelease(
        void *Data) noexcept
    {
        RTCPP_EXCEPTION_BLOCK *Block = static_cast<RTCPP_EXCEPTION_BLOCK *>(Data);

        if (!Block || InterlockedDecrement(&Block->References) != 0)
            return;

        switch (Block->Kind)
        {
        case RtcppOwnCopy:
            RtcppDestroyObject(Block->Object, Block->ThrowInfo, Block->ImageBase);
            if (Block->Module)
                FreeLibrary(Block->Module);
            free(Block);
            break;

        case RtcppRuntimeCopy:
            RtcppEpDestroy(Block->Runtime);
            free(Block);
            break;

        default:
            break;
        }
    }

    /* "throw;" from a frame the C++ handler owns, so the runtime substitutes the active record */
    __declspec(noinline) void
    RtcppRethrowThroughCxx()
    {
        try
        {
            throw;
        }
        catch (RtcppNeverThrown &)
        {
        }
    }

    bool
    RtcppInRuntime(
        const void *Address) noexcept
    {
        HMODULE Module = nullptr;

        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                static_cast<LPCWSTR>(Address), &Module))
            return false;
        return Module == RtcppRuntimeModule;
    }

    int
    RtcppCaptureFilter(
        PEXCEPTION_POINTERS Pointers,
        RTCPP_CAPTURE *Capture) noexcept
    {
        const EXCEPTION_RECORD *Record = Pointers->ExceptionRecord;

        if (Record->ExceptionCode == RTCPP_CXX_EXCEPTION)
        {
            if (Record->NumberParameters >= 3 && Record->ExceptionInformation[0] >= RTCPP_EH_MAGIC_FIRST &&
                Record->ExceptionInformation[0] <= RTCPP_EH_MAGIC_LAST && Record->ExceptionInformation[1] && Record->ExceptionInformation[2])
            {
                Capture->Object = Record->ExceptionInformation[1];
                Capture->ThrowInfo = Record->ExceptionInformation[2];
                Capture->ImageBase = Record->NumberParameters >= 4 ? Record->ExceptionInformation[3] : 0;
                Capture->Found = TRUE;
            }
            return EXCEPTION_EXECUTE_HANDLER;
        }

        /* The ReactOS handler faults on a rethrow when no exception is active */
        if (Record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && RtcppInRuntime(Record->ExceptionAddress))
            return EXCEPTION_EXECUTE_HANDLER;

        /* A structured exception caught by catch (...) has no C++ object to copy */
        Capture->Foreign = TRUE;
        return EXCEPTION_EXECUTE_HANDLER;
    }

    /* Not noexcept and never inlined: a __try in a noexcept function needs a handler msvcrt lacks */
    __declspec(noinline) void
    RtcppCaptureCurrent(
        RTCPP_CAPTURE *Capture)
    {
        __try
        {
            RtcppRethrowThroughCxx();
        }
        __except (RtcppCaptureFilter(GetExceptionInformation(), Capture))
        {
        }
    }

    /* Copies the captured object into a new block; the original stays owned by the runtime */
    void *
    RtcppCopyCaptured(
        const RTCPP_CAPTURE &Capture) noexcept
    {
        const RTCPP_THROW_INFO *Info = reinterpret_cast<const RTCPP_THROW_INFO *>(Capture.ThrowInfo);
        const RTCPP_CATCHABLE_TYPE *Type = RtcppExactType(Info, Capture.ImageBase);
        RTCPP_EXCEPTION_BLOCK *Block;

        if (!Type || Type->Size <= 0)
            return RtcppBadExceptionPointer();

        Block = RtcppNewBlock(RtcppOwnCopy, static_cast<size_t>(Type->Size));
        if (!Block)
            return RtcppBadExceptionPointer();

        try
        {
            RtcppCopyObject(Block->Object, reinterpret_cast<const void *>(Capture.Object), Type, Capture.ImageBase);
        }
        catch (...)
        {
            free(Block);
            return RtcppBadExceptionPointer();
        }

        Block->ThrowInfo = Info;
        Block->ImageBase = Capture.ImageBase;

        /* Keeps the image holding the copy constructor, destructor and ThrowInfo loaded */
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(Info), &Block->Module))
            Block->Module = nullptr;
        return Block;
    }

    __declspec(noinline) void
    RtcppThrowCopy(
        const RTCPP_EXCEPTION_BLOCK *Block)
    {
        const RTCPP_CATCHABLE_TYPE *Type = RtcppExactType(Block->ThrowInfo, Block->ImageBase);
        void *Object = RtcppAlign16(_alloca(static_cast<size_t>(Type->Size) + 15));

        /* The copy lives in this frame, which stays intact until the catch that takes it completes */
        RtcppCopyObject(Object, Block->Object, Type, Block->ImageBase);
        _CxxThrowException(Object, reinterpret_cast<_ThrowInfo *>(const_cast<RTCPP_THROW_INFO *>(Block->ThrowInfo)));
    }
}

std::exception_ptr::exception_ptr(
    const exception_ptr &Other) noexcept : _Data(Other._Data)
{
    if (_Data)
        InterlockedIncrement(&static_cast<RTCPP_EXCEPTION_BLOCK *>(_Data)->References);
}

std::exception_ptr &
std::exception_ptr::operator=(
    const exception_ptr &Other) noexcept
{
    exception_ptr(Other)._Swap(*this);
    return *this;
}

std::exception_ptr::~exception_ptr()
{
    RtcppRelease(_Data);
}

std::exception_ptr
std::current_exception() noexcept
{
    exception_ptr Result;

    if (RtcppHaveRuntimeApi())
    {
        RTCPP_EXCEPTION_BLOCK *Block = RtcppNewBlock(RtcppRuntimeCopy, 0);

        if (!Block)
        {
            Result._Data = RtcppBadExceptionPointer();
            return Result;
        }

        RtcppEpCreate(Block->Runtime);
        RtcppEpCurrent(Block->Runtime);
        if (!RtcppEpToBool(Block->Runtime))
        {
            RtcppEpDestroy(Block->Runtime);
            free(Block);
            return Result;
        }
        Result._Data = Block;
        return Result;
    }

    RTCPP_CAPTURE Capture = {};

    RtcppCaptureCurrent(&Capture);
    if (Capture.Found)
        Result._Data = RtcppCopyCaptured(Capture);
    else if (Capture.Foreign)
        Result._Data = RtcppBadExceptionPointer();
    return Result;
}

void
std::rethrow_exception(
    exception_ptr Pointer)
{
    const RTCPP_EXCEPTION_BLOCK *Block = static_cast<const RTCPP_EXCEPTION_BLOCK *>(Pointer._Data);

    if (!Block)
        terminate();

    switch (Block->Kind)
    {
    case RtcppOwnCopy:
        RtcppThrowCopy(Block);
        break;

    case RtcppRuntimeCopy:
        RtcppEpRethrow(Block->Runtime);
        break;

    default:
        break;
    }
    throw bad_exception();
}

/* Lets the tests tell which of the two paths is active */
namespace std
{
    bool _Rt_exception_ptr_uses_runtime() noexcept;
}

bool
std::_Rt_exception_ptr_uses_runtime() noexcept
{
    return RtcppHaveRuntimeApi();
}

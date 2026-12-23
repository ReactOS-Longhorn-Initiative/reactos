/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Win32 file access behind basic_filebuf
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <fstream>
#include <new>
#include <string>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>
#include <winnls.h>

/*
 * Mode table, as fopen reads it: "w" out[|trunc], "a" [out|]app, "r" in, "r+" in|out,
 * "w+" in|out|trunc, "a+" in[|out]|app. Anything else does not open. binary and ate change nothing here.
 */
void *
std::_Rt_file_open(
    const wchar_t *Name,
    ios_base::openmode Mode) noexcept
{
    const ios_base::openmode Kind = Mode & (ios_base::in | ios_base::out | ios_base::trunc | ios_base::app);
    DWORD Access;
    DWORD Disposition;

    if (!Name)
        return nullptr;

    switch (Kind)
    {
    case ios_base::out:
    case ios_base::out | ios_base::trunc:
        Access = GENERIC_WRITE;
        Disposition = CREATE_ALWAYS;
        break;
    case ios_base::app:
    case ios_base::out | ios_base::app:
        Access = FILE_APPEND_DATA | SYNCHRONIZE;
        Disposition = OPEN_ALWAYS;
        break;
    case ios_base::in:
        Access = GENERIC_READ;
        Disposition = OPEN_EXISTING;
        break;
    case ios_base::in | ios_base::out:
        Access = GENERIC_READ | GENERIC_WRITE;
        Disposition = OPEN_EXISTING;
        break;
    case ios_base::in | ios_base::out | ios_base::trunc:
        Access = GENERIC_READ | GENERIC_WRITE;
        Disposition = CREATE_ALWAYS;
        break;
    case ios_base::in | ios_base::app:
    case ios_base::in | ios_base::out | ios_base::app:
        Access = GENERIC_READ | FILE_APPEND_DATA | SYNCHRONIZE;
        Disposition = OPEN_ALWAYS;
        break;
    default:
        return nullptr;
    }

    HANDLE File = CreateFileW(Name, Access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, Disposition,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (File == INVALID_HANDLE_VALUE)
        return nullptr;
    return File;
}

/* Narrow names are in the ANSI code page, as the C runtime takes them */
void *
std::_Rt_file_open(
    const char *Name,
    ios_base::openmode Mode) noexcept
{
    if (!Name)
        return nullptr;

    const int Size = MultiByteToWideChar(CP_ACP, 0, Name, -1, nullptr, 0);
    if (Size <= 0)
        return nullptr;

    wchar_t Small[MAX_PATH];
    wchar_t *Wide = Size <= MAX_PATH ? Small : new (std::nothrow) wchar_t[Size];
    if (!Wide)
        return nullptr;

    void *File = nullptr;
    if (MultiByteToWideChar(CP_ACP, 0, Name, -1, Wide, Size) > 0)
        File = _Rt_file_open(Wide, Mode);
    if (Wide != Small)
        delete[] Wide;
    return File;
}

long long
std::_Rt_file_read(
    void *Handle,
    void *Buffer,
    size_t Size) noexcept
{
    DWORD Read = 0;
    const DWORD Chunk = Size > 0x40000000 ? 0x40000000 : static_cast<DWORD>(Size);

    if (!ReadFile(static_cast<HANDLE>(Handle), Buffer, Chunk, &Read, nullptr))
        return GetLastError() == ERROR_BROKEN_PIPE ? 0 : -1;
    return static_cast<long long>(Read);
}

bool
std::_Rt_file_write(
    void *Handle,
    const void *Buffer,
    size_t Size) noexcept
{
    const char *Bytes = static_cast<const char *>(Buffer);

    while (Size > 0)
    {
        DWORD Written = 0;
        const DWORD Chunk = Size > 0x40000000 ? 0x40000000 : static_cast<DWORD>(Size);

        if (!WriteFile(static_cast<HANDLE>(Handle), Bytes, Chunk, &Written, nullptr) || Written == 0)
            return false;
        Bytes += Written;
        Size -= Written;
    }
    return true;
}

long long
std::_Rt_file_seek(
    void *Handle,
    long long Offset,
    ios_base::seekdir Way) noexcept
{
    LARGE_INTEGER Distance;
    LARGE_INTEGER Position;
    const DWORD Method = Way == ios_base::beg ? FILE_BEGIN : (Way == ios_base::cur ? FILE_CURRENT : FILE_END);

    Distance.QuadPart = Offset;
    if (!SetFilePointerEx(static_cast<HANDLE>(Handle), Distance, &Position, Method))
        return -1;
    return Position.QuadPart;
}

bool
std::_Rt_file_close(
    void *Handle) noexcept
{
    return CloseHandle(static_cast<HANDLE>(Handle)) != FALSE;
}

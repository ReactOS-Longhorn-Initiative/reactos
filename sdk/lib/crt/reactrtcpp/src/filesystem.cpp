/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     std::filesystem operations, directory iteration and path text conversions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <filesystem>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windef.h>
#include <winbase.h>
#include <winnls.h>
#include <winerror.h>

namespace fs = std::filesystem;
using std::error_code;
using std::errc;

namespace
{
    constexpr DWORD RtcppFsctlGetReparsePoint = 0x000900A8;
    constexpr DWORD RtcppTagSymlink = 0xA000000C;
    constexpr DWORD RtcppTagMountPoint = 0xA0000003;
    constexpr DWORD RtcppTagNameSurrogate = 0x20000000;
    constexpr DWORD RtcppSymlinkDirectory = 0x1;
    constexpr DWORD RtcppSymlinkUnprivileged = 0x2;
    constexpr DWORD RtcppReparseBufferSize = 16 * 1024;
    constexpr DWORD RtcppSettableAttributes = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM |
                                              FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_OFFLINE |
                                              FILE_ATTRIBUTE_NOT_CONTENT_INDEXED;
    constexpr fs::perms RtcppWriteBits = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;

    typedef BOOLEAN(WINAPI *PRTCPP_CREATE_SYMBOLIC_LINK)(LPCWSTR, LPCWSTR, DWORD);
    typedef DWORD(WINAPI *PRTCPP_GET_FINAL_PATH)(HANDLE, LPWSTR, DWORD, DWORD);

    /* Layout of the reparse data FSCTL_GET_REPARSE_POINT returns for links */
    struct RTCPP_REPARSE_LINK
    {
        ULONG ReparseTag;
        USHORT ReparseDataLength;
        USHORT Reserved;
        USHORT SubstituteNameOffset;
        USHORT SubstituteNameLength;
        USHORT PrintNameOffset;
        USHORT PrintNameLength;
    };

    /* What one query learned about a file */
    struct RTCPP_FS_INFO
    {
        DWORD Attributes;
        DWORD ReparseTag;
        ULONGLONG Size;
        LONGLONG WriteTime;
    };

    class RtcppHandle
    {
    public:
        explicit RtcppHandle(
            HANDLE Value) : Handle(Value)
        {
        }

        RtcppHandle(const RtcppHandle &) = delete;
        RtcppHandle &operator=(const RtcppHandle &) = delete;

        ~RtcppHandle()
        {
            if (Handle != INVALID_HANDLE_VALUE)
                CloseHandle(Handle);
        }

        HANDLE Handle;
    };

    error_code
    RtcppError(
        DWORD Code)
    {
        return error_code(static_cast<int>(Code), std::system_category());
    }

    error_code
    RtcppLastError()
    {
        return RtcppError(GetLastError());
    }

    bool
    RtcppIsNotFound(
        DWORD Code)
    {
        return Code == ERROR_FILE_NOT_FOUND || Code == ERROR_PATH_NOT_FOUND || Code == ERROR_INVALID_NAME ||
               Code == ERROR_INVALID_DRIVE || Code == ERROR_BAD_NETPATH || Code == ERROR_BAD_NET_NAME ||
               Code == ERROR_BAD_PATHNAME || Code == ERROR_NOT_READY || Code == ERROR_DIRECTORY;
    }

    LONGLONG
    RtcppFileTime(
        const FILETIME &Time)
    {
        return static_cast<LONGLONG>(static_cast<ULONGLONG>(Time.dwHighDateTime) << 32 | Time.dwLowDateTime);
    }

    HMODULE
    RtcppKernel32()
    {
        return GetModuleHandleW(L"kernel32.dll");
    }

    HANDLE
    RtcppOpen(
        const fs::path &Where,
        DWORD Access,
        DWORD Flags)
    {
        return CreateFileW(Where.c_str(), Access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS | Flags, nullptr);
    }

    /* Attributes of the entry itself, without following links; returns a Win32 error or 0 */
    DWORD
    RtcppQueryEntry(
        const fs::path &Where,
        RTCPP_FS_INFO *Info)
    {
        WIN32_FILE_ATTRIBUTE_DATA Data;
        WIN32_FIND_DATAW Find;
        HANDLE Search;

        if (Where.empty())
            return ERROR_PATH_NOT_FOUND;

        if (GetFileAttributesExW(Where.c_str(), GetFileExInfoStandard, &Data))
        {
            Info->Attributes = Data.dwFileAttributes;
            Info->Size = static_cast<ULONGLONG>(Data.nFileSizeHigh) << 32 | Data.nFileSizeLow;
            Info->WriteTime = RtcppFileTime(Data.ftLastWriteTime);
            Info->ReparseTag = 0;
            if (!(Data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                return 0;
        }
        else
        {
            const DWORD Error = GetLastError();

            /* Files held open without sharing, like the page file, still show up in a directory scan */
            if (Error != ERROR_SHARING_VIOLATION && Error != ERROR_ACCESS_DENIED)
                return Error;
        }

        Search = FindFirstFileW(Where.c_str(), &Find);
        if (Search == INVALID_HANDLE_VALUE)
            return GetLastError();
        FindClose(Search);

        Info->Attributes = Find.dwFileAttributes;
        Info->Size = static_cast<ULONGLONG>(Find.nFileSizeHigh) << 32 | Find.nFileSizeLow;
        Info->WriteTime = RtcppFileTime(Find.ftLastWriteTime);
        Info->ReparseTag = (Find.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? Find.dwReserved0 : 0;
        return 0;
    }

    bool
    RtcppIsLink(
        const RTCPP_FS_INFO &Info)
    {
        return (Info.Attributes & FILE_ATTRIBUTE_REPARSE_POINT) && (Info.ReparseTag & RtcppTagNameSurrogate);
    }

    /* Attributes of what a link resolves to */
    DWORD
    RtcppQueryTarget(
        const fs::path &Where,
        RTCPP_FS_INFO *Info)
    {
        BY_HANDLE_FILE_INFORMATION Data;
        RtcppHandle File(RtcppOpen(Where, FILE_READ_ATTRIBUTES, 0));

        if (File.Handle == INVALID_HANDLE_VALUE)
            return GetLastError();
        if (!GetFileInformationByHandle(File.Handle, &Data))
            return GetLastError();

        Info->Attributes = Data.dwFileAttributes;
        Info->Size = static_cast<ULONGLONG>(Data.nFileSizeHigh) << 32 | Data.nFileSizeLow;
        Info->WriteTime = RtcppFileTime(Data.ftLastWriteTime);
        Info->ReparseTag = 0;
        return 0;
    }

    fs::file_status
    RtcppStatusOf(
        DWORD Attributes,
        DWORD ReparseTag,
        bool AsLink)
    {
        const fs::perms Perms = (Attributes & FILE_ATTRIBUTE_READONLY) ? fs::perms::all & ~RtcppWriteBits : fs::perms::all;

        if (AsLink && (Attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        {
            if (ReparseTag == RtcppTagSymlink)
                return fs::file_status(fs::file_type::symlink, Perms);
            if (ReparseTag == RtcppTagMountPoint)
                return fs::file_status(fs::file_type::junction, Perms);
        }
        return fs::file_status((Attributes & FILE_ATTRIBUTE_DIRECTORY) ? fs::file_type::directory : fs::file_type::regular, Perms);
    }

    fs::file_status
    RtcppStatus(
        const fs::path &Where,
        bool Follow,
        error_code &Code)
    {
        RTCPP_FS_INFO Info;
        DWORD Error = RtcppQueryEntry(Where, &Info);

        if (Error == 0 && Follow && RtcppIsLink(Info))
            Error = RtcppQueryTarget(Where, &Info);

        if (Error != 0)
        {
            Code = RtcppError(Error);
            if (RtcppIsNotFound(Error))
                return fs::file_status(fs::file_type::not_found);
            return fs::file_status();
        }

        Code.clear();
        return RtcppStatusOf(Info.Attributes, Info.ReparseTag, !Follow);
    }

    void
    RtcppThrowIf(
        const error_code &Code,
        const char *What,
        const fs::path &Path1)
    {
        if (Code)
            throw fs::filesystem_error(What, Path1, Code);
    }

    void
    RtcppThrowIf(
        const error_code &Code,
        const char *What,
        const fs::path &Path1,
        const fs::path &Path2)
    {
        if (Code)
            throw fs::filesystem_error(What, Path1, Path2, Code);
    }

    bool
    RtcppHas(
        fs::copy_options Options,
        fs::copy_options Flag)
    {
        return (Options & Flag) != fs::copy_options::none;
    }

    void
    RtcppCreateLink(
        const fs::path &Target,
        const fs::path &NewLink,
        DWORD Flags,
        error_code &Code)
    {
        const auto Create = reinterpret_cast<PRTCPP_CREATE_SYMBOLIC_LINK>(
            reinterpret_cast<void *>(GetProcAddress(RtcppKernel32(), "CreateSymbolicLinkW")));
        fs::path Native(Target);

        if (!Create)
        {
            Code = std::make_error_code(errc::function_not_supported);
            return;
        }

        /* Links store the target text as given, and the kernel only parses backslashes in it */
        Native.make_preferred();
        if (Create(NewLink.c_str(), Native.c_str(), Flags | RtcppSymlinkUnprivileged))
        {
            Code.clear();
            return;
        }

        /* Older systems reject the unprivileged flag */
        if (GetLastError() == ERROR_INVALID_PARAMETER && Create(NewLink.c_str(), Native.c_str(), Flags))
        {
            Code.clear();
            return;
        }
        Code = RtcppLastError();
    }

    /* Strips the \\?\ prefix GetFinalPathNameByHandleW adds */
    fs::path
    RtcppStripLongPrefix(
        std::wstring Text)
    {
        if (Text.compare(0, 8, L"\\\\?\\UNC\\") == 0)
            return fs::path(L"\\\\" + Text.substr(8));
        if (Text.compare(0, 4, L"\\\\?\\") == 0 && Text.size() >= 6 && Text[5] == L':')
            return fs::path(Text.substr(4));
        return fs::path(std::move(Text));
    }

    fs::path
    RtcppWithoutTrailingSeparator(
        fs::path Where)
    {
        std::wstring Text = Where.native();

        while (Text.size() > Where.root_path().native().size() && fs::_Rt_fs_is_separator(Text.back()))
            Text.pop_back();
        return fs::path(std::move(Text));
    }

    void
    RtcppAppendCodePoint(
        std::wstring &Out,
        char32_t Value)
    {
        if (Value >= 0x10000)
        {
            Value -= 0x10000;
            Out.push_back(static_cast<wchar_t>(0xD800 + (Value >> 10)));
            Out.push_back(static_cast<wchar_t>(0xDC00 + (Value & 0x3FF)));
        }
        else
        {
            Out.push_back(static_cast<wchar_t>(Value));
        }
    }

    /* Decodes one UTF-16 code point; lone surrogates become U+FFFD */
    char32_t
    RtcppNextUtf16(
        const wchar_t *Text,
        size_t Count,
        size_t &Index)
    {
        const char32_t First = static_cast<char16_t>(Text[Index++]);

        if (First >= 0xD800 && First <= 0xDBFF && Index < Count)
        {
            const char32_t Second = static_cast<char16_t>(Text[Index]);
            if (Second >= 0xDC00 && Second <= 0xDFFF)
            {
                ++Index;
                return 0x10000 + ((First - 0xD800) << 10) + (Second - 0xDC00);
            }
        }
        if (First >= 0xD800 && First <= 0xDFFF)
            return 0xFFFD;
        return First;
    }
}

void
fs::_Rt_fs_append_narrow(
    std::wstring &Out,
    const char *Text,
    size_t Count)
{
    if (Count == 0)
        return;

    const int Needed = MultiByteToWideChar(CP_ACP, 0, Text, static_cast<int>(Count), nullptr, 0);
    if (Needed <= 0)
        std::_Rt_throw_win32_error(GetLastError(), "path conversion");

    const size_t Start = Out.size();
    Out.resize(Start + static_cast<size_t>(Needed));
    MultiByteToWideChar(CP_ACP, 0, Text, static_cast<int>(Count), Out.data() + Start, Needed);
}

void
fs::_Rt_fs_append_utf8(
    std::wstring &Out,
    const char8_t *Text,
    size_t Count)
{
    size_t Index = 0;

    while (Index < Count)
    {
        const unsigned char Lead = Text[Index];
        size_t Extra;
        char32_t Value;
        char32_t Minimum;

        if (Lead < 0x80)
        {
            Out.push_back(static_cast<wchar_t>(Lead));
            ++Index;
            continue;
        }

        if ((Lead & 0xE0) == 0xC0)
        {
            Extra = 1;
            Value = Lead & 0x1F;
            Minimum = 0x80;
        }
        else if ((Lead & 0xF0) == 0xE0)
        {
            Extra = 2;
            Value = Lead & 0x0F;
            Minimum = 0x800;
        }
        else if ((Lead & 0xF8) == 0xF0)
        {
            Extra = 3;
            Value = Lead & 0x07;
            Minimum = 0x10000;
        }
        else
        {
            Out.push_back(L'\xFFFD');
            ++Index;
            continue;
        }

        size_t Used = 1;
        bool Valid = true;
        for (; Used <= Extra; ++Used)
        {
            if (Index + Used >= Count || (Text[Index + Used] & 0xC0) != 0x80)
            {
                Valid = false;
                break;
            }
            Value = (Value << 6) | (Text[Index + Used] & 0x3F);
        }

        if (!Valid || Value < Minimum || Value > 0x10FFFF || (Value >= 0xD800 && Value <= 0xDFFF))
        {
            Out.push_back(L'\xFFFD');
            Index += Used;
            continue;
        }

        RtcppAppendCodePoint(Out, Value);
        Index += Extra + 1;
    }
}

void
fs::_Rt_fs_append_utf32(
    std::wstring &Out,
    const char32_t *Text,
    size_t Count)
{
    for (size_t Index = 0; Index < Count; ++Index)
    {
        const char32_t Value = Text[Index];

        if (Value > 0x10FFFF || (Value >= 0xD800 && Value <= 0xDFFF))
            Out.push_back(L'\xFFFD');
        else
            RtcppAppendCodePoint(Out, Value);
    }
}

std::string
fs::_Rt_fs_to_narrow(
    const wchar_t *Text,
    size_t Count)
{
    std::string Out;

    if (Count == 0)
        return Out;

    const int Needed = WideCharToMultiByte(CP_ACP, 0, Text, static_cast<int>(Count), nullptr, 0, nullptr, nullptr);
    if (Needed <= 0)
        std::_Rt_throw_win32_error(GetLastError(), "path conversion");

    Out.resize(static_cast<size_t>(Needed));
    WideCharToMultiByte(CP_ACP, 0, Text, static_cast<int>(Count), Out.data(), Needed, nullptr, nullptr);
    return Out;
}

std::u8string
fs::_Rt_fs_to_utf8(
    const wchar_t *Text,
    size_t Count)
{
    std::u8string Out;
    size_t Index = 0;

    Out.reserve(Count);
    while (Index < Count)
    {
        const char32_t Value = RtcppNextUtf16(Text, Count, Index);

        if (Value < 0x80)
        {
            Out.push_back(static_cast<char8_t>(Value));
        }
        else if (Value < 0x800)
        {
            Out.push_back(static_cast<char8_t>(0xC0 | (Value >> 6)));
            Out.push_back(static_cast<char8_t>(0x80 | (Value & 0x3F)));
        }
        else if (Value < 0x10000)
        {
            Out.push_back(static_cast<char8_t>(0xE0 | (Value >> 12)));
            Out.push_back(static_cast<char8_t>(0x80 | ((Value >> 6) & 0x3F)));
            Out.push_back(static_cast<char8_t>(0x80 | (Value & 0x3F)));
        }
        else
        {
            Out.push_back(static_cast<char8_t>(0xF0 | (Value >> 18)));
            Out.push_back(static_cast<char8_t>(0x80 | ((Value >> 12) & 0x3F)));
            Out.push_back(static_cast<char8_t>(0x80 | ((Value >> 6) & 0x3F)));
            Out.push_back(static_cast<char8_t>(0x80 | (Value & 0x3F)));
        }
    }
    return Out;
}

std::u32string
fs::_Rt_fs_to_utf32(
    const wchar_t *Text,
    size_t Count)
{
    std::u32string Out;
    size_t Index = 0;

    Out.reserve(Count);
    while (Index < Count)
        Out.push_back(RtcppNextUtf16(Text, Count, Index));
    return Out;
}

/* directory_entry */

void
fs::directory_entry::refresh()
{
    error_code Code;

    refresh(Code);
    RtcppThrowIf(Code, "directory_entry::refresh", _Path);
}

void
fs::directory_entry::refresh(
    error_code &Code) noexcept
{
    RTCPP_FS_INFO Info;
    const DWORD Error = RtcppQueryEntry(_Path, &Info);

    _Cache = _Rt_fs_cache();
    if (Error == 0)
    {
        _Cache._State = 1;
        _Cache._Attributes = Info.Attributes;
        _Cache._Reparse_tag = Info.ReparseTag;
        _Cache._Size = Info.Size;
        _Cache._Write_time = Info.WriteTime;
        Code.clear();
    }
    else if (RtcppIsNotFound(Error))
    {
        /* A missing file is a valid answer, not an error */
        _Cache._State = 2;
        Code.clear();
    }
    else
    {
        Code = RtcppError(Error);
    }
}

fs::file_status
fs::directory_entry::status() const
{
    error_code Code;
    const file_status Result = status(Code);

    if (Result.type() == file_type::none)
        RtcppThrowIf(Code, "directory_entry::status", _Path);
    return Result;
}

fs::file_status
fs::directory_entry::status(
    error_code &Code) const noexcept
{
    if (_Cache._State == 2)
    {
        Code = RtcppError(ERROR_FILE_NOT_FOUND);
        return file_status(file_type::not_found);
    }

    if (_Cache._State == 1)
    {
        RTCPP_FS_INFO Info = { _Cache._Attributes, _Cache._Reparse_tag, _Cache._Size, _Cache._Write_time };
        if (!RtcppIsLink(Info))
        {
            Code.clear();
            return RtcppStatusOf(Info.Attributes, Info.ReparseTag, false);
        }
    }
    return filesystem::status(_Path, Code);
}

fs::file_status
fs::directory_entry::symlink_status() const
{
    error_code Code;
    const file_status Result = symlink_status(Code);

    if (Result.type() == file_type::none)
        RtcppThrowIf(Code, "directory_entry::symlink_status", _Path);
    return Result;
}

fs::file_status
fs::directory_entry::symlink_status(
    error_code &Code) const noexcept
{
    if (_Cache._State == 2)
    {
        Code = RtcppError(ERROR_FILE_NOT_FOUND);
        return file_status(file_type::not_found);
    }

    if (_Cache._State == 1)
    {
        Code.clear();
        return RtcppStatusOf(_Cache._Attributes, _Cache._Reparse_tag, true);
    }
    return filesystem::symlink_status(_Path, Code);
}

uintmax_t
fs::directory_entry::file_size() const
{
    error_code Code;
    const uintmax_t Result = file_size(Code);

    RtcppThrowIf(Code, "directory_entry::file_size", _Path);
    return Result;
}

uintmax_t
fs::directory_entry::file_size(
    error_code &Code) const noexcept
{
    if (_Cache._State == 1 && !(_Cache._Attributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
    {
        Code.clear();
        return _Cache._Size;
    }
    return filesystem::file_size(_Path, Code);
}

uintmax_t
fs::directory_entry::hard_link_count() const
{
    error_code Code;
    const uintmax_t Result = hard_link_count(Code);

    RtcppThrowIf(Code, "directory_entry::hard_link_count", _Path);
    return Result;
}

uintmax_t
fs::directory_entry::hard_link_count(
    error_code &Code) const noexcept
{
    return filesystem::hard_link_count(_Path, Code);
}

fs::file_time_type
fs::directory_entry::last_write_time() const
{
    error_code Code;
    const file_time_type Result = last_write_time(Code);

    RtcppThrowIf(Code, "directory_entry::last_write_time", _Path);
    return Result;
}

fs::file_time_type
fs::directory_entry::last_write_time(
    error_code &Code) const noexcept
{
    if (_Cache._State == 1 && !(_Cache._Attributes & FILE_ATTRIBUTE_REPARSE_POINT))
    {
        Code.clear();
        return file_time_type(file_time_type::duration(_Cache._Write_time));
    }
    return filesystem::last_write_time(_Path, Code);
}

/* Directory scans */

fs::_Rt_fs_dir_state::~_Rt_fs_dir_state()
{
    if (_Handle)
        FindClose(static_cast<HANDLE>(_Handle));
}

namespace
{
    bool
    RtcppIsDots(
        const wchar_t *Name)
    {
        return Name[0] == L'.' && (Name[1] == L'\0' || (Name[1] == L'.' && Name[2] == L'\0'));
    }
}

bool
fs::_Rt_fs_dir_state::_Rt_open(
    const path &Where,
    directory_options Opts,
    error_code &Code)
{
    WIN32_FIND_DATAW Data;
    std::wstring Pattern = Where.native();

    _Directory = Where;
    _Options = Opts;

    if (Pattern.empty())
    {
        Code = RtcppError(ERROR_PATH_NOT_FOUND);
        return false;
    }
    if (!_Rt_fs_is_separator(Pattern.back()) && !(Pattern.size() == 2 && Pattern[1] == L':'))
        Pattern += L'\\';
    Pattern += L'*';

    HANDLE Search = FindFirstFileW(Pattern.c_str(), &Data);
    if (Search == INVALID_HANDLE_VALUE)
    {
        const DWORD Error = GetLastError();

        /* A root with no entries has no "." either */
        if (Error == ERROR_FILE_NOT_FOUND || Error == ERROR_NO_MORE_FILES)
        {
            const DWORD Attributes = GetFileAttributesW(Where.c_str());
            if (Attributes != INVALID_FILE_ATTRIBUTES && (Attributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                Code.clear();
                return false;
            }
        }

        if (Error == ERROR_ACCESS_DENIED && (Opts & directory_options::skip_permission_denied) != directory_options::none)
        {
            Code.clear();
            return false;
        }

        Code = RtcppError(Error);
        return false;
    }

    _Handle = Search;
    while (RtcppIsDots(Data.cFileName))
    {
        if (!FindNextFileW(Search, &Data))
        {
            const DWORD Error = GetLastError();

            if (Error == ERROR_NO_MORE_FILES)
                Code.clear();
            else
                Code = RtcppError(Error);
            return false;
        }
    }

    _Entry._Path = _Directory / Data.cFileName;
    _Entry._Cache._State = 1;
    _Entry._Cache._Attributes = Data.dwFileAttributes;
    _Entry._Cache._Reparse_tag = (Data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? Data.dwReserved0 : 0;
    _Entry._Cache._Size = static_cast<ULONGLONG>(Data.nFileSizeHigh) << 32 | Data.nFileSizeLow;
    _Entry._Cache._Write_time = RtcppFileTime(Data.ftLastWriteTime);
    Code.clear();
    return true;
}

bool
fs::_Rt_fs_dir_state::_Rt_advance(
    error_code &Code)
{
    WIN32_FIND_DATAW Data;

    do
    {
        if (!FindNextFileW(static_cast<HANDLE>(_Handle), &Data))
        {
            const DWORD Error = GetLastError();

            if (Error == ERROR_NO_MORE_FILES)
                Code.clear();
            else
                Code = RtcppError(Error);
            return false;
        }
    } while (RtcppIsDots(Data.cFileName));

    _Entry._Path = _Directory / Data.cFileName;
    _Entry._Cache._State = 1;
    _Entry._Cache._Attributes = Data.dwFileAttributes;
    _Entry._Cache._Reparse_tag = (Data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? Data.dwReserved0 : 0;
    _Entry._Cache._Size = static_cast<ULONGLONG>(Data.nFileSizeHigh) << 32 | Data.nFileSizeLow;
    _Entry._Cache._Write_time = RtcppFileTime(Data.ftLastWriteTime);
    Code.clear();
    return true;
}

fs::directory_iterator::directory_iterator(
    const path &Where) : directory_iterator(Where, directory_options::none)
{
}

fs::directory_iterator::directory_iterator(
    const path &Where,
    directory_options Opts)
{
    error_code Code;

    *this = directory_iterator(Where, Opts, Code);
    RtcppThrowIf(Code, "directory_iterator::directory_iterator", Where);
}

fs::directory_iterator::directory_iterator(
    const path &Where,
    error_code &Code) : directory_iterator(Where, directory_options::none, Code)
{
}

fs::directory_iterator::directory_iterator(
    const path &Where,
    directory_options Opts,
    error_code &Code)
{
    auto State = std::make_shared<_Rt_fs_dir_state>();

    if (State->_Rt_open(Where, Opts, Code))
        _State = std::move(State);
}

fs::directory_iterator &
fs::directory_iterator::operator++()
{
    error_code Code;
    const path Directory = _State->_Directory;

    increment(Code);
    RtcppThrowIf(Code, "directory_iterator::operator++", Directory);
    return *this;
}

fs::directory_iterator &
fs::directory_iterator::increment(
    error_code &Code)
{
    if (!_State->_Rt_advance(Code))
        _State.reset();
    return *this;
}

namespace
{
    /* Whether the recursive iterator steps into the current entry */
    bool
    RtcppShouldRecurse(
        const fs::directory_entry &Entry,
        fs::directory_options Options)
    {
        error_code Ignored;
        const fs::file_status Link = Entry.symlink_status(Ignored);

        if (fs::is_directory(Link))
            return true;
        if (Link.type() != fs::file_type::symlink && Link.type() != fs::file_type::junction)
            return false;
        if ((Options & fs::directory_options::follow_directory_symlink) == fs::directory_options::none)
            return false;
        return fs::is_directory(Entry.status(Ignored));
    }
}

fs::recursive_directory_iterator::recursive_directory_iterator(
    const path &Where)
{
    error_code Code;

    _Rt_start(Where, directory_options::none, Code);
    RtcppThrowIf(Code, "recursive_directory_iterator::recursive_directory_iterator", Where);
}

fs::recursive_directory_iterator::recursive_directory_iterator(
    const path &Where,
    directory_options Opts)
{
    error_code Code;

    _Rt_start(Where, Opts, Code);
    RtcppThrowIf(Code, "recursive_directory_iterator::recursive_directory_iterator", Where);
}

fs::recursive_directory_iterator::recursive_directory_iterator(
    const path &Where,
    directory_options Opts,
    error_code &Code)
{
    _Rt_start(Where, Opts, Code);
}

fs::recursive_directory_iterator::recursive_directory_iterator(
    const path &Where,
    error_code &Code)
{
    _Rt_start(Where, directory_options::none, Code);
}

void
fs::recursive_directory_iterator::_Rt_start(
    const path &Where,
    directory_options Opts,
    error_code &Code)
{
    auto Top = std::make_shared<_Rt_fs_dir_state>();

    _State.reset();
    if (!Top->_Rt_open(Where, Opts, Code))
        return;

    auto State = std::make_shared<_Rt_fs_recursive_state>();
    State->_Options = Opts;
    State->_Stack.push_back(std::move(Top));
    _State = std::move(State);
}

/* Advances the innermost scan and drops scans that are done */
void
fs::recursive_directory_iterator::_Rt_unwind(
    error_code &Code)
{
    for (;;)
    {
        if (_State->_Stack.back()->_Rt_advance(Code))
            return;

        if (Code)
        {
            _State.reset();
            return;
        }

        _State->_Stack.pop_back();
        if (_State->_Stack.empty())
        {
            _State.reset();
            return;
        }
    }
}

fs::recursive_directory_iterator &
fs::recursive_directory_iterator::operator++()
{
    error_code Code;
    const path Current = _State->_Stack.back()->_Entry.path();

    increment(Code);
    RtcppThrowIf(Code, "recursive_directory_iterator::operator++", Current);
    return *this;
}

fs::recursive_directory_iterator &
fs::recursive_directory_iterator::increment(
    error_code &Code)
{
    _Rt_fs_recursive_state &State = *_State;
    const directory_entry &Entry = State._Stack.back()->_Entry;

    Code.clear();
    if (State._Pending && RtcppShouldRecurse(Entry, State._Options))
    {
        auto Child = std::make_shared<_Rt_fs_dir_state>();

        if (Child->_Rt_open(Entry.path(), State._Options, Code))
        {
            State._Stack.push_back(std::move(Child));
            return *this;
        }
        if (Code)
        {
            _State.reset();
            return *this;
        }
    }

    State._Pending = true;
    _Rt_unwind(Code);
    return *this;
}

void
fs::recursive_directory_iterator::pop()
{
    error_code Code;
    const path Current = _State->_Stack.back()->_Directory;

    pop(Code);
    RtcppThrowIf(Code, "recursive_directory_iterator::pop", Current);
}

void
fs::recursive_directory_iterator::pop(
    error_code &Code)
{
    Code.clear();
    _State->_Stack.pop_back();
    if (_State->_Stack.empty())
    {
        _State.reset();
        return;
    }

    _State->_Pending = true;
    _Rt_unwind(Code);
}

/* Operations */

fs::path
fs::absolute(
    const path &Where)
{
    error_code Code;
    path Result = absolute(Where, Code);

    RtcppThrowIf(Code, "absolute", Where);
    return Result;
}

fs::path
fs::absolute(
    const path &Where,
    error_code &Code)
{
    std::wstring Buffer(MAX_PATH, L'\0');

    Code.clear();
    if (Where.empty())
        return path();

    for (;;)
    {
        const DWORD Length = GetFullPathNameW(Where.c_str(), static_cast<DWORD>(Buffer.size()), Buffer.data(), nullptr);

        if (Length == 0)
        {
            Code = RtcppLastError();
            return path();
        }
        if (Length < Buffer.size())
        {
            Buffer.resize(Length);
            return path(std::move(Buffer));
        }
        Buffer.resize(Length);
    }
}

fs::path
fs::canonical(
    const path &Where)
{
    error_code Code;
    path Result = canonical(Where, Code);

    RtcppThrowIf(Code, "canonical", Where);
    return Result;
}

fs::path
fs::canonical(
    const path &Where,
    error_code &Code)
{
    if (Where.empty())
    {
        Code = RtcppError(ERROR_PATH_NOT_FOUND);
        return path();
    }

    RtcppHandle File(RtcppOpen(Where, FILE_READ_ATTRIBUTES, 0));
    if (File.Handle == INVALID_HANDLE_VALUE)
    {
        Code = RtcppLastError();
        return path();
    }

    const auto Final = reinterpret_cast<PRTCPP_GET_FINAL_PATH>(
        reinterpret_cast<void *>(GetProcAddress(RtcppKernel32(), "GetFinalPathNameByHandleW")));
    if (Final)
    {
        std::wstring Buffer(MAX_PATH, L'\0');

        for (;;)
        {
            const DWORD Length = Final(File.Handle, Buffer.data(), static_cast<DWORD>(Buffer.size()), 0);

            if (Length == 0)
                break;
            if (Length < Buffer.size())
            {
                Buffer.resize(Length);
                Code.clear();
                return RtcppStripLongPrefix(std::move(Buffer));
            }
            Buffer.resize(Length);
        }
    }

    /* No final path API: resolve lexically, which cannot see through links */
    path Result = absolute(Where, Code);
    if (Code)
        return path();
    return RtcppWithoutTrailingSeparator(Result.lexically_normal());
}

void
fs::copy(
    const path &From,
    const path &To)
{
    copy(From, To, copy_options::none);
}

void
fs::copy(
    const path &From,
    const path &To,
    error_code &Code)
{
    copy(From, To, copy_options::none, Code);
}

void
fs::copy(
    const path &From,
    const path &To,
    copy_options Options)
{
    error_code Code;

    copy(From, To, Options, Code);
    RtcppThrowIf(Code, "copy", From, To);
}

void
fs::copy(
    const path &From,
    const path &To,
    copy_options Options,
    error_code &Code)
{
    const bool LinkFrom = RtcppHas(Options, copy_options::copy_symlinks) || RtcppHas(Options, copy_options::skip_symlinks) ||
                          RtcppHas(Options, copy_options::create_symlinks);
    const bool LinkTo = RtcppHas(Options, copy_options::skip_symlinks) || RtcppHas(Options, copy_options::create_symlinks);
    error_code Ignored;

    const file_status FromStatus = LinkFrom ? symlink_status(From, Code) : status(From, Code);
    if (!exists(FromStatus))
    {
        if (!Code)
            Code = std::make_error_code(errc::no_such_file_or_directory);
        return;
    }

    const file_status ToStatus = LinkTo ? symlink_status(To, Ignored) : status(To, Ignored);
    Code.clear();

    if (exists(ToStatus) && equivalent(From, To, Ignored))
    {
        Code = std::make_error_code(errc::file_exists);
        return;
    }
    if (is_other(FromStatus) || is_other(ToStatus) || (is_directory(FromStatus) && is_regular_file(ToStatus)))
    {
        Code = std::make_error_code(errc::invalid_argument);
        return;
    }

    if (is_symlink(FromStatus))
    {
        if (RtcppHas(Options, copy_options::skip_symlinks))
            return;
        if (!exists(ToStatus) && RtcppHas(Options, copy_options::copy_symlinks))
        {
            copy_symlink(From, To, Code);
            return;
        }
        Code = std::make_error_code(errc::invalid_argument);
        return;
    }

    if (is_regular_file(FromStatus))
    {
        if (RtcppHas(Options, copy_options::directories_only))
            return;
        if (RtcppHas(Options, copy_options::create_symlinks))
            create_symlink(From, To, Code);
        else if (RtcppHas(Options, copy_options::create_hard_links))
            create_hard_link(From, To, Code);
        else if (is_directory(ToStatus))
            copy_file(From, To / From.filename(), Options, Code);
        else
            copy_file(From, To, Options, Code);
        return;
    }

    if (is_directory(FromStatus) && RtcppHas(Options, copy_options::create_symlinks))
    {
        Code = std::make_error_code(errc::is_a_directory);
        return;
    }

    /* Plain copy of a directory goes one level deep; recursive goes all the way */
    if (is_directory(FromStatus) && (RtcppHas(Options, copy_options::recursive) || Options == copy_options::none))
    {
        if (!exists(ToStatus))
        {
            create_directory(To, From, Code);
            if (Code)
                return;
        }

        for (directory_iterator Iter(From, Code), End; !Code && Iter != End; Iter.increment(Code))
        {
            copy(Iter->path(), To / Iter->path().filename(), Options | copy_options::_Rt_in_recursive_copy, Code);
            if (Code)
                return;
        }
    }
}

bool
fs::copy_file(
    const path &From,
    const path &To)
{
    return copy_file(From, To, copy_options::none);
}

bool
fs::copy_file(
    const path &From,
    const path &To,
    error_code &Code)
{
    return copy_file(From, To, copy_options::none, Code);
}

bool
fs::copy_file(
    const path &From,
    const path &To,
    copy_options Options)
{
    error_code Code;
    const bool Result = copy_file(From, To, Options, Code);

    RtcppThrowIf(Code, "copy_file", From, To);
    return Result;
}

bool
fs::copy_file(
    const path &From,
    const path &To,
    copy_options Options,
    error_code &Code)
{
    error_code Ignored;

    const file_status FromStatus = status(From, Code);
    if (Code)
        return false;
    if (!is_regular_file(FromStatus))
    {
        Code = std::make_error_code(is_directory(FromStatus) ? errc::is_a_directory : errc::not_supported);
        return false;
    }

    const file_status ToStatus = status(To, Ignored);
    if (exists(ToStatus))
    {
        if (!is_regular_file(ToStatus) || equivalent(From, To, Ignored))
        {
            Code = std::make_error_code(errc::file_exists);
            return false;
        }
        if (RtcppHas(Options, copy_options::skip_existing))
            return false;
        if (RtcppHas(Options, copy_options::update_existing))
        {
            if (last_write_time(From, Ignored) <= last_write_time(To, Ignored))
                return false;
        }
        else if (!RtcppHas(Options, copy_options::overwrite_existing))
        {
            Code = std::make_error_code(errc::file_exists);
            return false;
        }
    }

    if (!CopyFileW(From.c_str(), To.c_str(), FALSE))
    {
        Code = RtcppLastError();
        return false;
    }
    return true;
}

void
fs::copy_symlink(
    const path &Existing,
    const path &NewLink)
{
    error_code Code;

    copy_symlink(Existing, NewLink, Code);
    RtcppThrowIf(Code, "copy_symlink", Existing, NewLink);
}

void
fs::copy_symlink(
    const path &Existing,
    const path &NewLink,
    error_code &Code) noexcept
{
    const path Target = read_symlink(Existing, Code);

    if (Code)
        return;

    const DWORD Attributes = GetFileAttributesW(Existing.c_str());
    if (Attributes != INVALID_FILE_ATTRIBUTES && (Attributes & FILE_ATTRIBUTE_DIRECTORY))
        create_directory_symlink(Target, NewLink, Code);
    else
        create_symlink(Target, NewLink, Code);
}

bool
fs::create_directories(
    const path &Where)
{
    error_code Code;
    const bool Result = create_directories(Where, Code);

    RtcppThrowIf(Code, "create_directories", Where);
    return Result;
}

bool
fs::create_directories(
    const path &Where,
    error_code &Code)
{
    std::vector<path> Missing;
    error_code Ignored;
    bool Created = false;

    Code.clear();
    if (Where.empty())
    {
        Code = std::make_error_code(errc::invalid_argument);
        return false;
    }

    const file_status Current = status(Where, Ignored);
    if (exists(Current))
    {
        if (!is_directory(Current))
            Code = std::make_error_code(errc::file_exists);
        return false;
    }

    /* Walk up to the nearest ancestor that exists, then create downward */
    for (path Step = Where;;)
    {
        Missing.push_back(Step);

        const path Parent = Step.parent_path();
        if (Parent.empty() || Parent == Step)
            break;

        const file_status ParentStatus = status(Parent, Ignored);
        if (exists(ParentStatus))
        {
            if (!is_directory(ParentStatus))
            {
                Code = std::make_error_code(errc::not_a_directory);
                return false;
            }
            break;
        }
        Step = Parent;
    }

    for (size_t Index = Missing.size(); Index > 0; --Index)
    {
        const path &Step = Missing[Index - 1];
        const path Name = Step.filename();

        if (Name.empty() || Name == L"." || Name == L"..")
            continue;
        if (create_directory(Step, Code))
            Created = true;
        if (Code)
            return false;
    }
    return Created;
}

bool
fs::create_directory(
    const path &Where)
{
    error_code Code;
    const bool Result = create_directory(Where, Code);

    RtcppThrowIf(Code, "create_directory", Where);
    return Result;
}

namespace
{
    bool
    RtcppFinishCreateDirectory(
        const fs::path &Where,
        BOOL Done,
        error_code &Code)
    {
        if (Done)
        {
            Code.clear();
            return true;
        }

        const DWORD Error = GetLastError();
        if (Error == ERROR_ALREADY_EXISTS)
        {
            const DWORD Attributes = GetFileAttributesW(Where.c_str());
            if (Attributes != INVALID_FILE_ATTRIBUTES && (Attributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                Code.clear();
                return false;
            }
        }
        Code = RtcppError(Error);
        return false;
    }
}

bool
fs::create_directory(
    const path &Where,
    error_code &Code) noexcept
{
    return RtcppFinishCreateDirectory(Where, CreateDirectoryW(Where.c_str(), nullptr), Code);
}

bool
fs::create_directory(
    const path &Where,
    const path &Existing)
{
    error_code Code;
    const bool Result = create_directory(Where, Existing, Code);

    RtcppThrowIf(Code, "create_directory", Where, Existing);
    return Result;
}

bool
fs::create_directory(
    const path &Where,
    const path &Existing,
    error_code &Code) noexcept
{
    const DWORD Attributes = GetFileAttributesW(Existing.c_str());

    if (Attributes == INVALID_FILE_ATTRIBUTES)
    {
        Code = RtcppLastError();
        return false;
    }

    const BOOL Done = CreateDirectoryW(Where.c_str(), nullptr);
    const bool Result = RtcppFinishCreateDirectory(Where, Done, Code);

    /* The attributes Windows can carry over from the template directory */
    if (Result)
        SetFileAttributesW(Where.c_str(), (Attributes & RtcppSettableAttributes) ? (Attributes & RtcppSettableAttributes) : FILE_ATTRIBUTE_NORMAL);
    return Result;
}

void
fs::create_directory_symlink(
    const path &Target,
    const path &NewLink)
{
    error_code Code;

    create_directory_symlink(Target, NewLink, Code);
    RtcppThrowIf(Code, "create_directory_symlink", Target, NewLink);
}

void
fs::create_directory_symlink(
    const path &Target,
    const path &NewLink,
    error_code &Code) noexcept
{
    RtcppCreateLink(Target, NewLink, RtcppSymlinkDirectory, Code);
}

void
fs::create_hard_link(
    const path &Target,
    const path &NewLink)
{
    error_code Code;

    create_hard_link(Target, NewLink, Code);
    RtcppThrowIf(Code, "create_hard_link", Target, NewLink);
}

void
fs::create_hard_link(
    const path &Target,
    const path &NewLink,
    error_code &Code) noexcept
{
    if (CreateHardLinkW(NewLink.c_str(), Target.c_str(), nullptr))
        Code.clear();
    else
        Code = RtcppLastError();
}

void
fs::create_symlink(
    const path &Target,
    const path &NewLink)
{
    error_code Code;

    create_symlink(Target, NewLink, Code);
    RtcppThrowIf(Code, "create_symlink", Target, NewLink);
}

void
fs::create_symlink(
    const path &Target,
    const path &NewLink,
    error_code &Code) noexcept
{
    RtcppCreateLink(Target, NewLink, 0, Code);
}

fs::path
fs::current_path()
{
    error_code Code;
    path Result = current_path(Code);

    RtcppThrowIf(Code, "current_path", path());
    return Result;
}

fs::path
fs::current_path(
    error_code &Code)
{
    std::wstring Buffer(MAX_PATH, L'\0');

    for (;;)
    {
        const DWORD Length = GetCurrentDirectoryW(static_cast<DWORD>(Buffer.size()), Buffer.data());

        if (Length == 0)
        {
            Code = RtcppLastError();
            return path();
        }
        if (Length < Buffer.size())
        {
            Buffer.resize(Length);
            Code.clear();
            return path(std::move(Buffer));
        }
        Buffer.resize(Length);
    }
}

void
fs::current_path(
    const path &Where)
{
    error_code Code;

    current_path(Where, Code);
    RtcppThrowIf(Code, "current_path", Where);
}

void
fs::current_path(
    const path &Where,
    error_code &Code) noexcept
{
    if (SetCurrentDirectoryW(Where.c_str()))
        Code.clear();
    else
        Code = RtcppLastError();
}

bool
fs::equivalent(
    const path &Left,
    const path &Right)
{
    error_code Code;
    const bool Result = equivalent(Left, Right, Code);

    RtcppThrowIf(Code, "equivalent", Left, Right);
    return Result;
}

bool
fs::equivalent(
    const path &Left,
    const path &Right,
    error_code &Code) noexcept
{
    BY_HANDLE_FILE_INFORMATION LeftInfo;
    BY_HANDLE_FILE_INFORMATION RightInfo;
    RtcppHandle LeftFile(RtcppOpen(Left, 0, 0));

    if (LeftFile.Handle == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(LeftFile.Handle, &LeftInfo))
    {
        Code = RtcppLastError();
        return false;
    }

    RtcppHandle RightFile(RtcppOpen(Right, 0, 0));
    if (RightFile.Handle == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(RightFile.Handle, &RightInfo))
    {
        Code = RtcppLastError();
        return false;
    }

    Code.clear();
    return LeftInfo.dwVolumeSerialNumber == RightInfo.dwVolumeSerialNumber &&
           LeftInfo.nFileIndexHigh == RightInfo.nFileIndexHigh && LeftInfo.nFileIndexLow == RightInfo.nFileIndexLow;
}

uintmax_t
fs::file_size(
    const path &Where)
{
    error_code Code;
    const uintmax_t Result = file_size(Where, Code);

    RtcppThrowIf(Code, "file_size", Where);
    return Result;
}

uintmax_t
fs::file_size(
    const path &Where,
    error_code &Code) noexcept
{
    RTCPP_FS_INFO Info;
    DWORD Error = RtcppQueryEntry(Where, &Info);

    if (Error == 0 && RtcppIsLink(Info))
        Error = RtcppQueryTarget(Where, &Info);
    if (Error != 0)
    {
        Code = RtcppError(Error);
        return static_cast<uintmax_t>(-1);
    }

    if (Info.Attributes & FILE_ATTRIBUTE_DIRECTORY)
    {
        Code = std::make_error_code(errc::is_a_directory);
        return static_cast<uintmax_t>(-1);
    }

    Code.clear();
    return Info.Size;
}

uintmax_t
fs::hard_link_count(
    const path &Where)
{
    error_code Code;
    const uintmax_t Result = hard_link_count(Where, Code);

    RtcppThrowIf(Code, "hard_link_count", Where);
    return Result;
}

uintmax_t
fs::hard_link_count(
    const path &Where,
    error_code &Code) noexcept
{
    BY_HANDLE_FILE_INFORMATION Info;
    RtcppHandle File(RtcppOpen(Where, FILE_READ_ATTRIBUTES, 0));

    if (File.Handle == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(File.Handle, &Info))
    {
        Code = RtcppLastError();
        return static_cast<uintmax_t>(-1);
    }

    Code.clear();
    return Info.nNumberOfLinks;
}

bool
fs::is_empty(
    const path &Where)
{
    error_code Code;
    const bool Result = is_empty(Where, Code);

    RtcppThrowIf(Code, "is_empty", Where);
    return Result;
}

bool
fs::is_empty(
    const path &Where,
    error_code &Code)
{
    const file_status Status = status(Where, Code);

    if (Code)
        return false;

    if (is_directory(Status))
    {
        const directory_iterator Iter(Where, Code);
        return !Code && Iter == directory_iterator();
    }

    const uintmax_t Size = file_size(Where, Code);
    return !Code && Size == 0;
}

fs::file_time_type
fs::last_write_time(
    const path &Where)
{
    error_code Code;
    const file_time_type Result = last_write_time(Where, Code);

    RtcppThrowIf(Code, "last_write_time", Where);
    return Result;
}

fs::file_time_type
fs::last_write_time(
    const path &Where,
    error_code &Code) noexcept
{
    FILETIME Write;
    RtcppHandle File(RtcppOpen(Where, FILE_READ_ATTRIBUTES, 0));

    if (File.Handle == INVALID_HANDLE_VALUE || !GetFileTime(File.Handle, nullptr, nullptr, &Write))
    {
        Code = RtcppLastError();
        return file_time_type::min();
    }

    Code.clear();
    return file_time_type(file_time_type::duration(RtcppFileTime(Write)));
}

void
fs::last_write_time(
    const path &Where,
    file_time_type NewTime)
{
    error_code Code;

    last_write_time(Where, NewTime, Code);
    RtcppThrowIf(Code, "last_write_time", Where);
}

void
fs::last_write_time(
    const path &Where,
    file_time_type NewTime,
    error_code &Code) noexcept
{
    const ULONGLONG Ticks = static_cast<ULONGLONG>(NewTime.time_since_epoch().count());
    FILETIME Write;
    RtcppHandle File(RtcppOpen(Where, FILE_WRITE_ATTRIBUTES, 0));

    Write.dwLowDateTime = static_cast<DWORD>(Ticks);
    Write.dwHighDateTime = static_cast<DWORD>(Ticks >> 32);
    if (File.Handle == INVALID_HANDLE_VALUE || !SetFileTime(File.Handle, nullptr, nullptr, &Write))
        Code = RtcppLastError();
    else
        Code.clear();
}

void
fs::permissions(
    const path &Where,
    perms Perms,
    perm_options Options)
{
    error_code Code;

    permissions(Where, Perms, Options, Code);
    RtcppThrowIf(Code, "permissions", Where);
}

void
fs::permissions(
    const path &Where,
    perms Perms,
    error_code &Code) noexcept
{
    permissions(Where, Perms, perm_options::replace, Code);
}

/* Windows keeps only a read-only bit: any write permission clears it, none sets it */
void
fs::permissions(
    const path &Where,
    perms Perms,
    perm_options Options,
    error_code &Code)
{
    const perm_options Mode = Options & (perm_options::replace | perm_options::add | perm_options::remove);

    if (Mode != perm_options::replace && Mode != perm_options::add && Mode != perm_options::remove)
    {
        Code = std::make_error_code(errc::invalid_argument);
        return;
    }

    const DWORD Attributes = GetFileAttributesW(Where.c_str());
    if (Attributes == INVALID_FILE_ATTRIBUTES)
    {
        Code = RtcppLastError();
        return;
    }

    const perms Current = (Attributes & FILE_ATTRIBUTE_READONLY) ? perms::all & ~RtcppWriteBits : perms::all;
    perms Wanted;
    if (Mode == perm_options::replace)
        Wanted = Perms & perms::mask;
    else if (Mode == perm_options::add)
        Wanted = Current | (Perms & perms::mask);
    else
        Wanted = Current & ~(Perms & perms::mask);

    DWORD NewAttributes = Attributes & RtcppSettableAttributes;
    if ((Wanted & RtcppWriteBits) != perms::none)
        NewAttributes &= ~FILE_ATTRIBUTE_READONLY;
    else
        NewAttributes |= FILE_ATTRIBUTE_READONLY;

    if (NewAttributes != (Attributes & RtcppSettableAttributes) &&
        !SetFileAttributesW(Where.c_str(), NewAttributes ? NewAttributes : FILE_ATTRIBUTE_NORMAL))
    {
        Code = RtcppLastError();
        return;
    }
    Code.clear();
}

fs::path
fs::proximate(
    const path &Where,
    error_code &Code)
{
    const path Base = current_path(Code);

    if (Code)
        return path();
    return proximate(Where, Base, Code);
}

fs::path
fs::proximate(
    const path &Where,
    const path &Base)
{
    error_code Code;
    path Result = proximate(Where, Base, Code);

    RtcppThrowIf(Code, "proximate", Where, Base);
    return Result;
}

fs::path
fs::proximate(
    const path &Where,
    const path &Base,
    error_code &Code)
{
    const path Left = weakly_canonical(Where, Code);

    if (Code)
        return path();

    const path Right = weakly_canonical(Base, Code);
    if (Code)
        return path();
    return Left.lexically_proximate(Right);
}

fs::path
fs::read_symlink(
    const path &Link)
{
    error_code Code;
    path Result = read_symlink(Link, Code);

    RtcppThrowIf(Code, "read_symlink", Link);
    return Result;
}

fs::path
fs::read_symlink(
    const path &Link,
    error_code &Code)
{
    std::vector<unsigned char> Buffer(RtcppReparseBufferSize);
    DWORD Returned = 0;
    RtcppHandle File(RtcppOpen(Link, 0, FILE_FLAG_OPEN_REPARSE_POINT));

    if (File.Handle == INVALID_HANDLE_VALUE ||
        !DeviceIoControl(File.Handle, RtcppFsctlGetReparsePoint, nullptr, 0, Buffer.data(), static_cast<DWORD>(Buffer.size()),
                         &Returned, nullptr))
    {
        Code = RtcppLastError();
        return path();
    }

    RTCPP_REPARSE_LINK Header;
    memcpy(&Header, Buffer.data(), sizeof(Header));

    /* Symbolic links carry a flags word before the names; mount points do not */
    size_t Names;
    if (Header.ReparseTag == RtcppTagSymlink)
        Names = sizeof(Header) + sizeof(ULONG);
    else if (Header.ReparseTag == RtcppTagMountPoint)
        Names = sizeof(Header);
    else
    {
        Code = std::make_error_code(errc::invalid_argument);
        return path();
    }

    USHORT Offset = Header.PrintNameOffset;
    USHORT Length = Header.PrintNameLength;
    if (Length == 0)
    {
        Offset = Header.SubstituteNameOffset;
        Length = Header.SubstituteNameLength;
    }
    if (Names + Offset + Length > Returned)
    {
        Code = std::make_error_code(errc::invalid_argument);
        return path();
    }

    std::wstring Text(Length / sizeof(wchar_t), L'\0');
    memcpy(Text.data(), Buffer.data() + Names + Offset, Length);
    if (Text.compare(0, 4, L"\\??\\") == 0)
        Text.erase(0, 4);

    Code.clear();
    return path(std::move(Text));
}

fs::path
fs::relative(
    const path &Where,
    error_code &Code)
{
    const path Base = current_path(Code);

    if (Code)
        return path();
    return relative(Where, Base, Code);
}

fs::path
fs::relative(
    const path &Where,
    const path &Base)
{
    error_code Code;
    path Result = relative(Where, Base, Code);

    RtcppThrowIf(Code, "relative", Where, Base);
    return Result;
}

fs::path
fs::relative(
    const path &Where,
    const path &Base,
    error_code &Code)
{
    const path Left = weakly_canonical(Where, Code);

    if (Code)
        return path();

    const path Right = weakly_canonical(Base, Code);
    if (Code)
        return path();
    return Left.lexically_relative(Right);
}

bool
fs::remove(
    const path &Where)
{
    error_code Code;
    const bool Result = remove(Where, Code);

    RtcppThrowIf(Code, "remove", Where);
    return Result;
}

bool
fs::remove(
    const path &Where,
    error_code &Code) noexcept
{
    const DWORD Attributes = GetFileAttributesW(Where.c_str());

    if (Attributes == INVALID_FILE_ATTRIBUTES)
    {
        const DWORD Error = GetLastError();

        if (RtcppIsNotFound(Error))
            Code.clear();
        else
            Code = RtcppError(Error);
        return false;
    }

    /* Directory links have the directory bit, so they go through RemoveDirectoryW without touching the target */
    const auto Delete = [&]() {
        return (Attributes & FILE_ATTRIBUTE_DIRECTORY) ? RemoveDirectoryW(Where.c_str()) : DeleteFileW(Where.c_str());
    };

    BOOL Done = Delete();
    if (!Done && GetLastError() == ERROR_ACCESS_DENIED && (Attributes & FILE_ATTRIBUTE_READONLY))
    {
        const DWORD Writable = Attributes & RtcppSettableAttributes & ~FILE_ATTRIBUTE_READONLY;

        if (SetFileAttributesW(Where.c_str(), Writable ? Writable : FILE_ATTRIBUTE_NORMAL))
            Done = Delete();
        else
            SetLastError(ERROR_ACCESS_DENIED);
    }

    if (!Done)
    {
        Code = RtcppLastError();
        return false;
    }
    Code.clear();
    return true;
}

uintmax_t
fs::remove_all(
    const path &Where)
{
    error_code Code;
    const uintmax_t Result = remove_all(Where, Code);

    RtcppThrowIf(Code, "remove_all", Where);
    return Result;
}

uintmax_t
fs::remove_all(
    const path &Where,
    error_code &Code)
{
    const file_status Status = symlink_status(Where, Code);
    uintmax_t Count = 0;

    if (Status.type() == file_type::not_found)
    {
        Code.clear();
        return 0;
    }
    if (Code)
        return static_cast<uintmax_t>(-1);

    /* Links are removed themselves; only real directories are walked */
    if (is_directory(Status))
    {
        std::vector<path> Children;

        for (directory_iterator Iter(Where, Code), End; !Code && Iter != End; Iter.increment(Code))
            Children.push_back(Iter->path());
        if (Code)
            return static_cast<uintmax_t>(-1);

        for (const path &Child : Children)
        {
            const uintmax_t Removed = remove_all(Child, Code);

            if (Code)
                return static_cast<uintmax_t>(-1);
            Count += Removed;
        }
    }

    if (remove(Where, Code))
        ++Count;
    if (Code)
        return static_cast<uintmax_t>(-1);
    return Count;
}

void
fs::rename(
    const path &From,
    const path &To)
{
    error_code Code;

    rename(From, To, Code);
    RtcppThrowIf(Code, "rename", From, To);
}

void
fs::rename(
    const path &From,
    const path &To,
    error_code &Code) noexcept
{
    if (MoveFileExW(From.c_str(), To.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
    {
        Code.clear();
        return;
    }

    /* POSIX lets a directory replace an empty directory; MoveFileExW does not */
    const DWORD Error = GetLastError();
    const DWORD FromAttributes = GetFileAttributesW(From.c_str());
    const DWORD ToAttributes = GetFileAttributesW(To.c_str());
    if (FromAttributes != INVALID_FILE_ATTRIBUTES && ToAttributes != INVALID_FILE_ATTRIBUTES &&
        (FromAttributes & ToAttributes & FILE_ATTRIBUTE_DIRECTORY) && RemoveDirectoryW(To.c_str()))
    {
        if (MoveFileExW(From.c_str(), To.c_str(), 0))
        {
            Code.clear();
            return;
        }
        Code = RtcppLastError();
        CreateDirectoryW(To.c_str(), nullptr);
        return;
    }
    Code = RtcppError(Error);
}

void
fs::resize_file(
    const path &Where,
    uintmax_t NewSize)
{
    error_code Code;

    resize_file(Where, NewSize, Code);
    RtcppThrowIf(Code, "resize_file", Where);
}

void
fs::resize_file(
    const path &Where,
    uintmax_t NewSize,
    error_code &Code) noexcept
{
    LARGE_INTEGER Position;
    RtcppHandle File(CreateFileW(Where.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_EXISTING, 0, nullptr));

    if (NewSize > static_cast<uintmax_t>(0x7FFFFFFFFFFFFFFFLL))
    {
        Code = std::make_error_code(errc::file_too_large);
        return;
    }

    Position.QuadPart = static_cast<LONGLONG>(NewSize);
    if (File.Handle == INVALID_HANDLE_VALUE || !SetFilePointerEx(File.Handle, Position, nullptr, FILE_BEGIN) ||
        !SetEndOfFile(File.Handle))
    {
        Code = RtcppLastError();
        return;
    }
    Code.clear();
}

fs::space_info
fs::space(
    const path &Where)
{
    error_code Code;
    const space_info Result = space(Where, Code);

    RtcppThrowIf(Code, "space", Where);
    return Result;
}

fs::space_info
fs::space(
    const path &Where,
    error_code &Code) noexcept
{
    const space_info Failed = { static_cast<uintmax_t>(-1), static_cast<uintmax_t>(-1), static_cast<uintmax_t>(-1) };
    ULARGE_INTEGER Available;
    ULARGE_INTEGER Total;
    ULARGE_INTEGER Free;

    const DWORD Attributes = GetFileAttributesW(Where.c_str());
    if (Attributes == INVALID_FILE_ATTRIBUTES)
    {
        Code = RtcppLastError();
        return Failed;
    }

    /* GetDiskFreeSpaceExW wants a directory */
    std::wstring Directory = Where.native();
    if (!(Attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        Directory = Where.parent_path().native();
        if (Directory.empty())
            Directory = L".";
    }
    if (!_Rt_fs_is_separator(Directory.back()))
        Directory += L'\\';

    if (!GetDiskFreeSpaceExW(Directory.c_str(), &Available, &Total, &Free))
    {
        Code = RtcppLastError();
        return Failed;
    }

    Code.clear();
    return space_info{ Total.QuadPart, Free.QuadPart, Available.QuadPart };
}

fs::file_status
fs::status(
    const path &Where)
{
    error_code Code;
    const file_status Result = status(Where, Code);

    if (Result.type() == file_type::none)
        RtcppThrowIf(Code, "status", Where);
    return Result;
}

fs::file_status
fs::status(
    const path &Where,
    error_code &Code) noexcept
{
    return RtcppStatus(Where, true, Code);
}

fs::file_status
fs::symlink_status(
    const path &Where)
{
    error_code Code;
    const file_status Result = symlink_status(Where, Code);

    if (Result.type() == file_type::none)
        RtcppThrowIf(Code, "symlink_status", Where);
    return Result;
}

fs::file_status
fs::symlink_status(
    const path &Where,
    error_code &Code) noexcept
{
    return RtcppStatus(Where, false, Code);
}

fs::path
fs::temp_directory_path()
{
    error_code Code;
    path Result = temp_directory_path(Code);

    RtcppThrowIf(Code, "temp_directory_path", Result);
    return Result;
}

fs::path
fs::temp_directory_path(
    error_code &Code)
{
    std::wstring Buffer(MAX_PATH + 1, L'\0');
    const DWORD Length = GetTempPathW(static_cast<DWORD>(Buffer.size()), Buffer.data());

    if (Length == 0 || Length > Buffer.size())
    {
        Code = RtcppLastError();
        return path();
    }

    Buffer.resize(Length);
    path Result = RtcppWithoutTrailingSeparator(path(std::move(Buffer)));
    error_code Ignored;
    if (!is_directory(status(Result, Ignored)))
    {
        Code = std::make_error_code(errc::not_a_directory);
        return Result;
    }

    Code.clear();
    return Result;
}

fs::path
fs::weakly_canonical(
    const path &Where)
{
    error_code Code;
    path Result = weakly_canonical(Where, Code);

    RtcppThrowIf(Code, "weakly_canonical", Where);
    return Result;
}

fs::path
fs::weakly_canonical(
    const path &Where,
    error_code &Code)
{
    error_code Query;

    Code.clear();
    if (Where.empty())
        return path();

    const file_status Whole = status(Where, Query);
    if (exists(Whole))
        return canonical(Where, Code);
    if (!status_known(Whole))
    {
        Code = Query;
        return path();
    }

    /* Find the longest leading part that exists */
    path Head;
    path::iterator Element = Where.begin();
    const path::iterator End = Where.end();
    for (; Element != End; ++Element)
    {
        const path Next = Head / *Element;
        const file_status Step = status(Next, Query);

        if (!exists(Step))
        {
            if (!status_known(Step))
            {
                Code = Query;
                return path();
            }
            break;
        }
        Head = Next;
    }

    path Result;
    if (!Head.empty())
    {
        Result = canonical(Head, Code);
        if (Code)
            return path();
    }

    for (; Element != End; ++Element)
        Result /= *Element;
    return Result.lexically_normal();
}

/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     generic_category and system_category
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <system_error>
#include <cstring>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>
#include <winerror.h>

namespace
{
    /* Fixed identities for the standard categories, the same in every module */
    constexpr unsigned long long RtcppGenericIdentity = 1;
    constexpr unsigned long long RtcppSystemIdentity = 2;

    class RtcppGenericCategory final : public std::error_category
    {
    public:
        constexpr RtcppGenericCategory() noexcept : error_category(RtcppGenericIdentity)
        {
        }

        const char *
        name() const noexcept override
        {
            return "generic";
        }

        std::string
        message(
            int Value) const override
        {
            const char *Text = strerror(Value);
            return Text ? Text : "unknown error";
        }
    };

    struct RTCPP_ERROR_MAP
    {
        DWORD Win32;
        std::errc Condition;
    };

    /* Win32 errors that correspond to a portable condition */
    const RTCPP_ERROR_MAP RtcppErrorMap[] = {
        { ERROR_ACCESS_DENIED, std::errc::permission_denied },
        { ERROR_ALREADY_EXISTS, std::errc::file_exists },
        { ERROR_BAD_UNIT, std::errc::no_such_device },
        { ERROR_BUFFER_OVERFLOW, std::errc::filename_too_long },
        { ERROR_BUSY, std::errc::device_or_resource_busy },
        { ERROR_BUSY_DRIVE, std::errc::device_or_resource_busy },
        { ERROR_CANNOT_MAKE, std::errc::permission_denied },
        { ERROR_CANTOPEN, std::errc::io_error },
        { ERROR_CANTREAD, std::errc::io_error },
        { ERROR_CANTWRITE, std::errc::io_error },
        { ERROR_CURRENT_DIRECTORY, std::errc::permission_denied },
        { ERROR_DEV_NOT_EXIST, std::errc::no_such_device },
        { ERROR_DEVICE_IN_USE, std::errc::device_or_resource_busy },
        { ERROR_DIR_NOT_EMPTY, std::errc::directory_not_empty },
        { ERROR_DIRECTORY, std::errc::invalid_argument },
        { ERROR_DISK_FULL, std::errc::no_space_on_device },
        { ERROR_FILE_EXISTS, std::errc::file_exists },
        { ERROR_FILE_NOT_FOUND, std::errc::no_such_file_or_directory },
        { ERROR_HANDLE_DISK_FULL, std::errc::no_space_on_device },
        { ERROR_INVALID_ACCESS, std::errc::permission_denied },
        { ERROR_INVALID_DRIVE, std::errc::no_such_device },
        { ERROR_INVALID_FUNCTION, std::errc::function_not_supported },
        { ERROR_INVALID_HANDLE, std::errc::invalid_argument },
        { ERROR_INVALID_NAME, std::errc::no_such_file_or_directory },
        { ERROR_INVALID_PARAMETER, std::errc::invalid_argument },
        { ERROR_LOCK_VIOLATION, std::errc::no_lock_available },
        { ERROR_LOCKED, std::errc::no_lock_available },
        { ERROR_NEGATIVE_SEEK, std::errc::invalid_argument },
        { ERROR_NOACCESS, std::errc::permission_denied },
        { ERROR_NOT_ENOUGH_MEMORY, std::errc::not_enough_memory },
        { ERROR_NOT_READY, std::errc::resource_unavailable_try_again },
        { ERROR_NOT_SAME_DEVICE, std::errc::cross_device_link },
        { ERROR_NOT_SUPPORTED, std::errc::not_supported },
        { ERROR_OPEN_FAILED, std::errc::io_error },
        { ERROR_OPERATION_ABORTED, std::errc::operation_canceled },
        { ERROR_OUTOFMEMORY, std::errc::not_enough_memory },
        { ERROR_PATH_NOT_FOUND, std::errc::no_such_file_or_directory },
        { ERROR_READ_FAULT, std::errc::io_error },
        { ERROR_RETRY, std::errc::resource_unavailable_try_again },
        { ERROR_SEEK, std::errc::io_error },
        { ERROR_SHARING_VIOLATION, std::errc::permission_denied },
        { ERROR_TIMEOUT, std::errc::timed_out },
        { ERROR_TOO_MANY_OPEN_FILES, std::errc::too_many_files_open },
        { ERROR_WRITE_FAULT, std::errc::io_error },
        { ERROR_WRITE_PROTECT, std::errc::permission_denied },
        { ERROR_SEM_TIMEOUT, std::errc::timed_out },
        { ERROR_BROKEN_PIPE, std::errc::broken_pipe },
        { ERROR_NO_DATA, std::errc::broken_pipe },
        { ERROR_FILENAME_EXCED_RANGE, std::errc::filename_too_long },
        { ERROR_ARITHMETIC_OVERFLOW, std::errc::value_too_large },
        { WAIT_TIMEOUT, std::errc::timed_out },
    };

    class RtcppSystemCategory final : public std::error_category
    {
    public:
        constexpr RtcppSystemCategory() noexcept : error_category(RtcppSystemIdentity)
        {
        }

        const char *
        name() const noexcept override
        {
            return "system";
        }

        std::error_condition
        default_error_condition(
            int Value) const noexcept override
        {
            if (Value == 0)
                return std::error_condition(0, std::generic_category());

            for (const RTCPP_ERROR_MAP &Entry : RtcppErrorMap)
            {
                if (Entry.Win32 == static_cast<DWORD>(Value))
                    return std::error_condition(static_cast<int>(Entry.Condition), std::generic_category());
            }
            return std::error_condition(Value, *this);
        }

        std::string
        message(
            int Value) const override
        {
            char *Buffer = nullptr;
            DWORD Length;

            Length = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                                    nullptr, static_cast<DWORD>(Value), 0, reinterpret_cast<char *>(&Buffer), 0, nullptr);
            if (!Length || !Buffer)
                return "unknown error";

            /* FormatMessage ends with a line break */
            while (Length && (Buffer[Length - 1] == '\n' || Buffer[Length - 1] == '\r' || Buffer[Length - 1] == ' '))
                Length--;

            std::string Text(Buffer, Length);
            LocalFree(Buffer);
            return Text;
        }
    };

    /* Constant initialized, so they exist before any dynamic initializer runs */
    constinit RtcppGenericCategory RtcppGeneric;
    constinit RtcppSystemCategory RtcppSystem;
}

const std::error_category &
std::generic_category() noexcept
{
    return RtcppGeneric;
}

const std::error_category &
std::system_category() noexcept
{
    return RtcppSystem;
}

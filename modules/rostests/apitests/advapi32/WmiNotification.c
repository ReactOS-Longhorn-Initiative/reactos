/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for registering and receiving WMI events
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <winioctl.h>
#include <wmium.h>

/* No provider has this one, but events can be waited for anyway */
static GUID UnknownGuid =
    { 0x2f7b9e11, 0x6ac0, 0x4d38, { 0x81, 0x5e, 0xc4, 0x02, 0x9f, 0x3a, 0x76, 0xdd } };

#define WAIT_FOR_EVENTS 0x228144

typedef struct _WAIT_REQUEST
{
    ULONG HandleCount;
    ULONG64 Handles[2];
} WAIT_REQUEST, *PWAIT_REQUEST;

/* Every call returns its error and also sets it */
#define ok_wmi(Call, Expected) \
    do \
    { \
        ULONG Error_; \
        SetLastError(0xdeadbeef); \
        Error_ = (Call); \
        ok(Error_ == (Expected), \
           #Call " returned %lu, expected %lu\n", Error_, (ULONG)(Expected)); \
        ok(GetLastError() == Error_, #Call " set %lu, returned %lu\n", GetLastError(), Error_); \
    } while (0)

static
VOID
WINAPI
EventCallback(
    PWNODE_HEADER Wnode,
    UINT_PTR Context)
{
    ok(FALSE, "Unexpected event\n");
}

static
VOID
WINAPI
OtherEventCallback(
    PWNODE_HEADER Wnode,
    UINT_PTR Context)
{
    ok(FALSE, "Unexpected event\n");
}

typedef
ULONG
(WINAPI *REGISTRATION_FUNCTION)(
    _In_ LPGUID Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags);

static
void
Test_Registration(
    _In_ REGISTRATION_FUNCTION Register)
{
    const ULONG Direct = NOTIFICATION_CALLBACK_DIRECT;
    ULONG i;

    /* The parameters */
    ok_wmi(Register(NULL, TRUE, EventCallback, 0, Direct), ERROR_INVALID_PARAMETER);
    ok_wmi(Register(NULL, FALSE, EventCallback, 0, Direct), ERROR_INVALID_PARAMETER);
    ok_wmi(Register(NULL, TRUE, NULL, 0, NOTIFICATION_CHECK_ACCESS), ERROR_INVALID_PARAMETER);
    ok_wmi(Register(&UnknownGuid, TRUE, NULL, 0, Direct), ERROR_INVALID_PARAMETER);
    ok_wmi(Register(&UnknownGuid, TRUE, EventCallback, 0, Direct | 1), ERROR_INVALID_PARAMETER);
    ok_wmi(Register(&UnknownGuid, TRUE, EventCallback, 0, Direct | NOTIFICATION_CHECK_ACCESS),
           ERROR_INVALID_PARAMETER);
    ok_wmi(Register(&UnknownGuid, TRUE, EventCallback, 0, 0x80000000), ERROR_INVALID_PARAMETER);

    /* Nothing was registered by any of these */
    ok_wmi(Register(&UnknownGuid, FALSE, EventCallback, 0, Direct), ERROR_WMI_ALREADY_DISABLED);

    /* Checking the access doesn't register either */
    ok_wmi(Register(&UnknownGuid, TRUE, NULL, 0, NOTIFICATION_CHECK_ACCESS), ERROR_SUCCESS);
    ok_wmi(Register(&UnknownGuid, FALSE, NULL, 0, NOTIFICATION_CHECK_ACCESS), ERROR_SUCCESS);
    ok_wmi(Register(&UnknownGuid, FALSE, NULL, 0, Direct), ERROR_WMI_ALREADY_DISABLED);

    ok_wmi(Register(&UnknownGuid, TRUE, EventCallback, 1, Direct), ERROR_SUCCESS);
    ok_wmi(Register(&UnknownGuid, TRUE, EventCallback, 2, Direct), ERROR_WMI_ALREADY_ENABLED);
    ok_wmi(Register(&UnknownGuid, TRUE, OtherEventCallback, 1, Direct), ERROR_SUCCESS);

    /* With two of them the callback has to be right */
    ok_wmi(Register(&UnknownGuid, FALSE, NULL, 0, Direct), ERROR_WMI_ALREADY_DISABLED);
    ok_wmi(Register(&UnknownGuid, FALSE, Test_Registration, 0, 0), ERROR_WMI_ALREADY_DISABLED);
    ok_wmi(Register(&UnknownGuid, FALSE, EventCallback, 0, 0), ERROR_SUCCESS);
    ok_wmi(Register(&UnknownGuid, FALSE, NULL, 0, 0), ERROR_SUCCESS);
    ok_wmi(Register(&UnknownGuid, FALSE, NULL, 0, 0), ERROR_WMI_ALREADY_DISABLED);

    /* Turning it on and off again must not hang */
    for (i = 0; i < 50; i++)
    {
        ok_wmi(Register(&UnknownGuid, TRUE, EventCallback, 0, Direct), ERROR_SUCCESS);
        ok_wmi(Register(&UnknownGuid, FALSE, EventCallback, 0, Direct), ERROR_SUCCESS);
    }
}

static
void
Test_Receive(void)
{
    WMIHANDLE Handle;
    ULONG Error;

    ok_wmi(WmiReceiveNotificationsW(0, NULL, EventCallback, 0), ERROR_INVALID_PARAMETER);
    ok_wmi(WmiReceiveNotificationsA(0, NULL, EventCallback, 0), ERROR_INVALID_PARAMETER);

    Handle = NULL;
    ok_wmi(WmiReceiveNotificationsW(1, &Handle, EventCallback, 0), ERROR_INVALID_HANDLE);
    ok_wmi(WmiReceiveNotificationsA(1, &Handle, EventCallback, 0), ERROR_INVALID_HANDLE);

    /* Not a data block */
    Handle = CreateEventW(NULL, TRUE, FALSE, NULL);
    ok_wmi(WmiReceiveNotificationsW(1, &Handle, EventCallback, 0), ERROR_INVALID_HANDLE);
    CloseHandle(Handle);

    /* Handles for events can't be used for queries */
    Error = WmiOpenBlock(&UnknownGuid, WMIGUID_NOTIFICATION, &Handle);
    ok_long(Error, ERROR_SUCCESS);
    if (Error == ERROR_SUCCESS)
    {
        ULONG Size = 0;

        ok_wmi(WmiQueryAllDataW(Handle, &Size, NULL), ERROR_ACCESS_DENIED);
        WmiCloseBlock(Handle);
    }

    ok_wmi(WmiOpenBlock(&UnknownGuid, WMIGUID_NOTIFICATION | WMIGUID_QUERY, &Handle),
           ERROR_INVALID_PARAMETER);
}

static
ULONG
SendWaitRequest(
    _In_ HANDLE Device,
    _In_ PWAIT_REQUEST Request,
    _In_ ULONG InputSize,
    _In_ ULONG OutputSize,
    _Inout_ LPOVERLAPPED Overlapped)
{
    static UCHAR Output[0x1000];
    ULONG ReturnSize;

    if (DeviceIoControl(Device,
                        WAIT_FOR_EVENTS,
                        Request,
                        InputSize,
                        Output,
                        OutputSize,
                        &ReturnSize,
                        Overlapped))
    {
        return ERROR_SUCCESS;
    }

    return GetLastError();
}

static
void
Test_Device(void)
{
    OVERLAPPED Overlapped = { 0 }, SecondOverlapped = { 0 };
    WAIT_REQUEST Request = { 0 };
    WMIHANDLE Block;
    HANDLE Device;
    ULONG Error, ReturnSize;

    Device = CreateFileW(L"\\\\.\\WMIDataDevice",
                         GENERIC_READ | GENERIC_WRITE,
                         0,
                         NULL,
                         OPEN_EXISTING,
                         FILE_FLAG_OVERLAPPED,
                         NULL);
    ok(Device != INVALID_HANDLE_VALUE, "Cannot open the WMI device: %lu\n", GetLastError());
    if (Device == INVALID_HANDLE_VALUE)
        return;

    Error = WmiOpenBlock(&UnknownGuid, WMIGUID_NOTIFICATION, &Block);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
    {
        CloseHandle(Device);
        return;
    }

    Overlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    SecondOverlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    Request.HandleCount = 1;
    Request.Handles[0] = (ULONG_PTR)Block;

    /* The sizes */
    ok_long(SendWaitRequest(Device, &Request, 0, 0x1000, &Overlapped), ERROR_INVALID_FUNCTION);
    ok_long(SendWaitRequest(Device, &Request, 8, 0x1000, &Overlapped), ERROR_INVALID_FUNCTION);
    ok_long(SendWaitRequest(Device, &Request, 15, 0x1000, &Overlapped), ERROR_INVALID_FUNCTION);
    ok_long(SendWaitRequest(Device, &Request, 16, 0, &Overlapped), ERROR_INVALID_FUNCTION);
    ok_long(SendWaitRequest(Device, &Request, 16, 0x37, &Overlapped), ERROR_INVALID_FUNCTION);

    /* The number of handles */
    Request.HandleCount = 2;
    ok_long(SendWaitRequest(Device, &Request, 16, 0x1000, &Overlapped), ERROR_INVALID_FUNCTION);
    Request.HandleCount = 0x20000001;
    ok_long(SendWaitRequest(Device, &Request, 24, 0x1000, &Overlapped), ERROR_INVALID_FUNCTION);
    Request.HandleCount = 0xffffffff;
    ok_long(SendWaitRequest(Device, &Request, 24, 0x1000, &Overlapped), ERROR_INVALID_FUNCTION);

    /* One bad handle spoils the whole request */
    Request.HandleCount = 2;
    ok_long(SendWaitRequest(Device, &Request, 24, 0x1000, &Overlapped), ERROR_INVALID_HANDLE);

    /* Canceling ends the wait */
    Request.HandleCount = 1;
    ok_long(SendWaitRequest(Device, &Request, 16, 0x38, &Overlapped), ERROR_IO_PENDING);
    ok_long(WaitForSingleObject(Overlapped.hEvent, 100), WAIT_TIMEOUT);
    ok(CancelIo(Device), "CancelIo failed: %lu\n", GetLastError());
    ok(!GetOverlappedResult(Device, &Overlapped, &ReturnSize, TRUE), "The wait worked\n");
    ok_long(GetLastError(), ERROR_OPERATION_ABORTED);

    /* Only the last wait counts, also if it has the same handle twice */
    ok_long(SendWaitRequest(Device, &Request, 16, 0x1000, &Overlapped), ERROR_IO_PENDING);
    Request.HandleCount = 2;
    Request.Handles[1] = Request.Handles[0];
    ok_long(SendWaitRequest(Device, &Request, 24, 0x1000, &SecondOverlapped), ERROR_IO_PENDING);
    ok(!GetOverlappedResult(Device, &Overlapped, &ReturnSize, TRUE), "The wait worked\n");
    ok_long(GetLastError(), ERROR_INVALID_HANDLE);
    ok_long(WaitForSingleObject(SecondOverlapped.hEvent, 100), WAIT_TIMEOUT);

    /* Closing the data block ends the wait as well */
    WmiCloseBlock(Block);
    ok(!GetOverlappedResult(Device, &SecondOverlapped, &ReturnSize, TRUE), "The wait worked\n");
    ok_long(GetLastError(), ERROR_INVALID_HANDLE);

    CloseHandle(Overlapped.hEvent);
    CloseHandle(SecondOverlapped.hEvent);
    CloseHandle(Device);
}

START_TEST(WmiNotification)
{
    winetest_push_context("Unicode");
    Test_Registration(WmiNotificationRegistrationW);
    winetest_pop_context();
    winetest_push_context("ANSI");
    Test_Registration(WmiNotificationRegistrationA);
    winetest_pop_context();
    Test_Receive();
    Test_Device();
}

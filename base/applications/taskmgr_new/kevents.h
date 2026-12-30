/*
 * PROJECT:     ReactOS Task Manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Live kernel events from the kernel logger session
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <string>
#include <vector>

/* The processor of an event that was not traced */
#define UNKNOWN_PROCESSOR 0xFFFFFFFF

typedef enum _KERNEL_EVENT_SOURCE
{
    ProcessSource,
    ThreadSource,
    ImageSource
} KERNEL_EVENT_SOURCE;

typedef enum _KERNEL_EVENT_ACTION
{
    StartAction,
    EndAction,
    RunningAction
} KERNEL_EVENT_ACTION;

typedef struct _KERNEL_EVENT
{
    KERNEL_EVENT_SOURCE Source;
    KERNEL_EVENT_ACTION Action;
    ULONG Processor;
    ULONG ProcessId;
    ULONG ParentId;
    ULONG ThreadId;
    ULONG ExitStatus;
    ULONG64 Address;
    LARGE_INTEGER Time;
    std::wstring Name;
    std::wstring CommandLine;
} KERNEL_EVENT, *PKERNEL_EVENT;

class KernelEvents
{
public:
    KernelEvents();
    ~KernelEvents();

    /** Starts listening. Window gets Message when events or a new state are waiting. */
    BOOL Start(_In_ HWND Window, _In_ UINT Message);
    void Stop();
    void Take(_Out_ std::vector<KERNEL_EVENT>& Events);

    BOOL IsActive() const { return m_IsActive; }
    ULONG GetError() const { return m_Error; }
    ULONG GetDropped() const { return m_Dropped; }

private:
    static DWORD WINAPI ThreadProc(_In_ PVOID Context);
    static VOID WINAPI RecordCallback(_In_ struct _EVENT_RECORD* Record);
    ULONG Listen();
    void Queue(_In_ const KERNEL_EVENT& Event);
    void Notify();

    CRITICAL_SECTION m_Lock;
    std::vector<KERNEL_EVENT> m_Events;
    HANDLE m_Thread;
    HWND m_Window;
    UINT m_Message;
    ULONG64 m_Trace;
    ULONG m_Error;
    ULONG m_Dropped;
    BOOL m_IsActive;
    BOOL m_IsOwner;
    BOOL m_IsStopping;
    BOOL m_IsNotified;
};

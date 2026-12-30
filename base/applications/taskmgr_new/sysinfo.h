/*
 * PROJECT:     ReactOS Task Manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Processor, memory and process sampling
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <string>
#include <vector>
#include <map>

#define HISTORY_LENGTH 60

/* The C++ headers remove the min and max macros */
template <class T, class U>
inline
T
Least(
    _In_ T First,
    _In_ U Second)
{
    return (First < (T)Second) ? First : (T)Second;
}

template <class T, class U>
inline
T
Most(
    _In_ T First,
    _In_ U Second)
{
    return (First > (T)Second) ? First : (T)Second;
}

/** Ring of the last samples of one value, the newest is at age 0. */
class History
{
public:
    History();
    void Push(_In_ double Value);
    double Get(_In_ int Age) const;
    double GetMaximum() const;

private:
    double m_Values[HISTORY_LENGTH];
    int m_Next;
};

typedef struct _CPU_STATE
{
    ULONG Core;
    ULONG Node;
    double Load;
    double Kernel;
    double Dpc;
    double Interrupt;
    double SwitchesPerSecond;
    double InterruptsPerSecond;
    double DpcsPerSecond;
    double IdleCyclesPerSecond;
    History LoadHistory;
    History KernelHistory;
} CPU_STATE, *PCPU_STATE;

typedef struct _MEMORY_STATE
{
    ULONG64 Total;
    ULONG64 Available;
    ULONG64 Cached;
    ULONG64 Committed;
    ULONG64 CommitLimit;
    ULONG64 PagedPool;
    ULONG64 NonPagedPool;
    double FaultsPerSecond;
} MEMORY_STATE, *PMEMORY_STATE;

typedef struct _IO_STATE
{
    double ReadBytes;
    double WriteBytes;
} IO_STATE, *PIO_STATE;

/** Running totals of a disk, times are in units of 100 ns. */
typedef struct _DISK_TOTALS
{
    LONGLONG QueryTime;
    LONGLONG IdleTime;
    LONGLONG TransferTime;
    LONGLONG BytesRead;
    LONGLONG BytesWritten;
    ULONG Reads;
    ULONG Writes;
} DISK_TOTALS, *PDISK_TOTALS;

typedef struct _DISK_STATE
{
    std::wstring Model;
    std::wstring Letters;
    ULONG64 Size;
    BOOL IsSystem;
    BOOL HasTotals;
    DISK_TOTALS Totals;
    double Active;
    double ResponseTime;    /* Milliseconds */
    double ReadBytes;
    double WriteBytes;
    double Reads;
    double Writes;
    ULONG QueueDepth;
    History ActiveHistory;
    History RateHistory;
    History WriteHistory;
} DISK_STATE, *PDISK_STATE;

typedef struct _PROCESS_STATE
{
    ULONG ProcessId;
    ULONG ParentId;
    ULONG SessionId;
    LONGLONG CreateTime;
    ULONG Threads;
    ULONG Handles;
    LONG BasePriority;
    ULONG64 CpuTime;
    ULONG64 CpuDelta;
    ULONG64 IoBytes;
    ULONG64 WorkingSet;
    ULONG64 PrivateBytes;
    double Cpu;
    double IoRate;
    ULONG PriorityClass;
    ULONG_PTR Affinity;
    BOOL IsSystemAccount;
    BOOL IsSeen;
    std::wstring Name;
    std::wstring Path;
    std::wstring User;
} PROCESS_STATE, *PPROCESS_STATE;

typedef struct _PROCESS_CHANGE
{
    BOOL IsStart;
    ULONG ProcessId;
    ULONG ParentId;
    std::wstring Name;
} PROCESS_CHANGE, *PPROCESS_CHANGE;

class SystemSampler
{
public:
    SystemSampler();

    BOOL Initialize();
    void Sample(_In_ BOOL WantDetails, _In_ BOOL WantIdleCycles);

    /** Finds new and ended processes between two samples, without touching the rates. */
    void UpdateProcesses(_In_ BOOL WantDetails) { SampleProcesses(0, WantDetails); }
    PPROCESS_STATE FindProcess(_In_ ULONG ProcessId);

    std::vector<CPU_STATE> Cpus;
    std::map<ULONG, PROCESS_STATE> Processes;
    std::map<ULONG, DISK_STATE> Disks;
    std::vector<PROCESS_CHANGE> Changes;
    std::wstring BrandString;
    ULONG SpeedMHz;
    ULONG CoreCount;
    ULONG NodeCount;
    ULONG ThreadCount;
    ULONG HandleCount;
    ULONG64 UpTime;
    double Load;
    double Kernel;
    double SwitchesPerSecond;
    BOOL HasIdleCycles;
    MEMORY_STATE Memory;
    IO_STATE Io;
    History LoadHistory;
    History KernelHistory;
    History MemoryHistory;
    History SwitchHistory;

private:
    void QueryTopology();
    void QueryBrand();
    void SampleProcessors(_In_ double Seconds, _In_ BOOL WantIdleCycles);
    void SamplePerformance(_In_ double Seconds);
    void FindDisks();
    void SampleDisks();
    void SampleProcesses(_In_ double Seconds, _In_ BOOL WantDetails);
    void DescribeProcess(_Inout_ PPROCESS_STATE Process);
    std::wstring LookupUser(_In_ HANDLE Process, _Out_ PBOOL IsSystemAccount);

    std::vector<UCHAR> m_ProcessBuffer;
    std::vector<UCHAR> m_LastTimes;
    std::vector<UCHAR> m_LastInterrupts;
    std::vector<ULONG64> m_LastIdleCycles;
    std::vector<UCHAR> m_LastPerformance;
    std::map<std::wstring, std::wstring> m_Users;
    ULONG64 m_LastSample;
    LONGLONG m_ElapsedTime;
    ULONG m_DiskAge;
    ULONG m_PageSize;
    BOOL m_HasProcesses;
};

BOOL
EnablePrivilege(
    _In_ PCWSTR Name);

/** True when the system stops if this process ends. */
BOOL
IsCriticalProcess(
    _In_ HANDLE Process);

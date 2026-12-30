/*
 * PROJECT:     ReactOS Task Manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Processor, memory and process sampling
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#define WIN32_NO_STATUS
#include <windows.h>
#include <winioctl.h>
#include <ntddstor.h>
#include <sddl.h>
#define NTOS_MODE_USER
#include <ndk/exfuncs.h>
#include <ndk/psfuncs.h>
#include <ndk/rtlfuncs.h>

#include "sysinfo.h"

/* Newer systems return more than the structure we were built with */
#define PERFORMANCE_BUFFER_SIZE 1024
#define PROCESS_BUFFER_SLACK    0x8000

#define MAX_DISKS               32

/* Samples between two searches for new disks */
#define DISK_SEARCH_PERIOD      10

/* Exported, but missing from our winbase.h */
EXTERN_C
BOOL
WINAPI
QueryFullProcessImageNameW(
    _In_ HANDLE Process,
    _In_ DWORD Flags,
    _Out_writes_to_(*Size, *Size) LPWSTR Name,
    _Inout_ PDWORD Size);

EXTERN_C
BOOL
WINAPI
GetLogicalProcessorInformation(
    _Out_writes_bytes_to_opt_(*Length, *Length) PSYSTEM_LOGICAL_PROCESSOR_INFORMATION Buffer,
    _Inout_ PDWORD Length);

/* HISTORY ********************************************************************/

History::History()
    : m_Next(0)
{
    ZeroMemory(m_Values, sizeof(m_Values));
}

void
History::Push(
    _In_ double Value)
{
    m_Values[m_Next] = Value;
    m_Next = (m_Next + 1) % HISTORY_LENGTH;
}

double
History::Get(
    _In_ int Age) const
{
    return m_Values[(m_Next + 2 * HISTORY_LENGTH - 1 - Age) % HISTORY_LENGTH];
}

double
History::GetMaximum() const
{
    double Maximum = 0;

    for (int i = 0; i < HISTORY_LENGTH; i++)
        Maximum = Most(Maximum, m_Values[i]);
    return Maximum;
}

/* HELPERS ********************************************************************/

static
double
Percent(
    _In_ LONGLONG Part,
    _In_ LONGLONG Whole)
{
    if (Whole <= 0 || Part <= 0)
        return 0;
    return Least(100.0, 100.0 * (double)Part / (double)Whole);
}

BOOL
EnablePrivilege(
    _In_ PCWSTR Name)
{
    TOKEN_PRIVILEGES Privileges = {};
    HANDLE Token;
    BOOL Result;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES, &Token))
        return FALSE;

    Privileges.PrivilegeCount = 1;
    Privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    Result = LookupPrivilegeValueW(NULL, Name, &Privileges.Privileges[0].Luid) &&
             AdjustTokenPrivileges(Token, FALSE, &Privileges, 0, NULL, NULL) &&
             GetLastError() == ERROR_SUCCESS;
    CloseHandle(Token);
    return Result;
}

BOOL
IsCriticalProcess(
    _In_ HANDLE Process)
{
    ULONG IsCritical = 0;
    NTSTATUS Status;

    Status = NtQueryInformationProcess(Process,
                                       ProcessBreakOnTermination,
                                       &IsCritical,
                                       sizeof(IsCritical),
                                       NULL);
    return NT_SUCCESS(Status) && IsCritical;
}

/* SAMPLER ********************************************************************/

SystemSampler::SystemSampler()
    : SpeedMHz(0), CoreCount(0), NodeCount(0), ThreadCount(0), HandleCount(0), UpTime(0),
      Load(0), Kernel(0), SwitchesPerSecond(0), HasIdleCycles(FALSE), m_LastSample(0),
      m_ElapsedTime(0), m_DiskAge(0), m_PageSize(0), m_HasProcesses(FALSE)
{
    ZeroMemory(&Memory, sizeof(Memory));
    ZeroMemory(&Io, sizeof(Io));
}

BOOL
SystemSampler::Initialize()
{
    SYSTEM_BASIC_INFORMATION Basic = {};
    NTSTATUS Status;

    Status = NtQuerySystemInformation(SystemBasicInformation, &Basic, sizeof(Basic), NULL);
    if (!NT_SUCCESS(Status))
        return FALSE;

    m_PageSize = Basic.PageSize;
    Memory.Total = (ULONG64)Basic.NumberOfPhysicalPages * m_PageSize;

    CPU_STATE Empty = CPU_STATE();
    Cpus.assign(Most((UCHAR)Basic.NumberOfProcessors, 1), Empty);
    QueryTopology();
    QueryBrand();
    return TRUE;
}

/** Finds the core and the NUMA node of each logical processor. */
void
SystemSampler::QueryTopology()
{
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> Records;
    DWORD Length = 0;
    BOOL IsKnown;

    /* The API and not the system class, which 32 bit processes can't use on 64 bit systems */
    IsKnown = GetLogicalProcessorInformation(NULL, &Length);
    if (!IsKnown && GetLastError() == ERROR_INSUFFICIENT_BUFFER && Length)
    {
        Records.resize(Length / sizeof(Records[0]) + 1);
        Length = (DWORD)(Records.size() * sizeof(Records[0]));
        IsKnown = GetLogicalProcessorInformation(&Records[0], &Length);
    }

    if (IsKnown)
    {
        Records.resize(Length / sizeof(Records[0]));
        for (size_t i = 0; i < Records.size(); i++)
        {
            ULONG_PTR Mask = Records[i].ProcessorMask;
            BOOL IsCore = (Records[i].Relationship == RelationProcessorCore);

            if (!IsCore && Records[i].Relationship != RelationNumaNode)
                continue;

            for (size_t Cpu = 0; Cpu < Cpus.size() && Cpu < sizeof(Mask) * 8; Cpu++)
            {
                if (!(Mask & ((ULONG_PTR)1 << Cpu)))
                    continue;
                if (IsCore)
                    Cpus[Cpu].Core = CoreCount;
                else
                    Cpus[Cpu].Node = Records[i].NumaNode.NodeNumber;
            }

            if (IsCore)
                CoreCount++;
            else
                NodeCount++;
        }
    }

    /* Without topology every processor is its own core */
    if (!CoreCount)
    {
        CoreCount = (ULONG)Cpus.size();
        for (size_t Cpu = 0; Cpu < Cpus.size(); Cpu++)
            Cpus[Cpu].Core = (ULONG)Cpu;
    }
    NodeCount = Most(NodeCount, 1);
}

void
SystemSampler::QueryBrand()
{
    static const WCHAR KeyName[] = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    CHAR Brand[256] = {};
    WCHAR Text[256] = {};
    DWORD Size, Type;
    HKEY Key;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, KeyName, 0, KEY_QUERY_VALUE, &Key) == ERROR_SUCCESS)
    {
        Size = sizeof(SpeedMHz);
        if (RegQueryValueExW(Key, L"~MHz", NULL, &Type, (PBYTE)&SpeedMHz, &Size) != ERROR_SUCCESS)
            SpeedMHz = 0;

        Size = sizeof(Text) - sizeof(WCHAR);
        if (RegQueryValueExW(Key, L"ProcessorNameString", NULL, &Type, (PBYTE)Text, &Size) !=
            ERROR_SUCCESS || Type != REG_SZ)
        {
            Text[0] = UNICODE_NULL;
        }
        RegCloseKey(Key);
    }

    /* The HAL knows the name best, the registry is the fallback */
    if (NT_SUCCESS(NtQuerySystemInformation(SystemProcessorBrandString, Brand, sizeof(Brand) - 1,
                                            NULL)) && Brand[0])
    {
        MultiByteToWideChar(CP_ACP, 0, Brand, -1, Text, _countof(Text));
    }

    BrandString = Text;
    size_t First = BrandString.find_first_not_of(L' ');
    BrandString.erase(0, First == std::wstring::npos ? BrandString.size() : First);
}

void
SystemSampler::Sample(
    _In_ BOOL WantDetails,
    _In_ BOOL WantIdleCycles)
{
    /* The performance counter can differ between processors, the tick count can't */
    ULONG64 Now = GetTickCount64();
    double Seconds = 0;

    if (m_LastSample)
        Seconds = (Now - m_LastSample) / 1000.0;
    m_LastSample = Now;
    UpTime = Now / 1000;

    SampleProcessors(Seconds, WantIdleCycles);
    SamplePerformance(Seconds);
    SampleDisks();
    SampleProcesses(Seconds, WantDetails);
}

void
SystemSampler::SampleProcessors(
    _In_ double Seconds,
    _In_ BOOL WantIdleCycles)
{
    size_t Count = Cpus.size();
    std::vector<UCHAR> Times(Count * sizeof(SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION));
    std::vector<UCHAR> Interrupts(Count * sizeof(SYSTEM_INTERRUPT_INFORMATION));
    std::vector<ULONG64> IdleCycles(Count);
    LONGLONG AllIdle = 0, AllKernel = 0, AllTime = 0;
    BOOL HasInterrupts;

    if (!NT_SUCCESS(NtQuerySystemInformation(SystemProcessorPerformanceInformation, &Times[0],
                                             (ULONG)Times.size(), NULL)))
    {
        return;
    }
    HasInterrupts = NT_SUCCESS(NtQuerySystemInformation(SystemInterruptInformation, &Interrupts[0],
                                                        (ULONG)Interrupts.size(), NULL));
    HasIdleCycles = WantIdleCycles &&
                    NT_SUCCESS(NtQuerySystemInformation(SystemProcessorIdleCycleTimeInformation,
                                                        &IdleCycles[0],
                                                        (ULONG)(Count * sizeof(IdleCycles[0])),
                                                        NULL));

    PSYSTEM_PROCESSOR_PERFORMANCE_INFORMATION New =
        (PSYSTEM_PROCESSOR_PERFORMANCE_INFORMATION)&Times[0];
    PSYSTEM_INTERRUPT_INFORMATION NewInterrupts = (PSYSTEM_INTERRUPT_INFORMATION)&Interrupts[0];

    SwitchesPerSecond = 0;
    m_ElapsedTime = 0;
    if (Seconds > 0 && m_LastTimes.size() == Times.size())
    {
        PSYSTEM_PROCESSOR_PERFORMANCE_INFORMATION Old =
            (PSYSTEM_PROCESSOR_PERFORMANCE_INFORMATION)&m_LastTimes[0];

        for (size_t i = 0; i < Count; i++)
        {
            CPU_STATE& Cpu = Cpus[i];
            LONGLONG Idle = New[i].IdleTime.QuadPart - Old[i].IdleTime.QuadPart;
            LONGLONG KernelTime = New[i].KernelTime.QuadPart - Old[i].KernelTime.QuadPart;
            LONGLONG Total = KernelTime + New[i].UserTime.QuadPart - Old[i].UserTime.QuadPart;

            /* The kernel time includes the idle time */
            Cpu.Load = Percent(Total - Idle, Total);
            Cpu.Kernel = Least(Percent(KernelTime - Idle, Total), Cpu.Load);
            Cpu.Dpc = Percent(New[i].DpcTime.QuadPart - Old[i].DpcTime.QuadPart, Total);
            Cpu.Interrupt = Percent(New[i].InterruptTime.QuadPart - Old[i].InterruptTime.QuadPart,
                                    Total);
            Cpu.InterruptsPerSecond = (New[i].InterruptCount - Old[i].InterruptCount) / Seconds;
            Cpu.LoadHistory.Push(Cpu.Load);
            Cpu.KernelHistory.Push(Cpu.Kernel);

            AllIdle += Idle;
            AllKernel += KernelTime;
            AllTime += Total;

            if (HasInterrupts && m_LastInterrupts.size() == Interrupts.size())
            {
                PSYSTEM_INTERRUPT_INFORMATION Last =
                    (PSYSTEM_INTERRUPT_INFORMATION)&m_LastInterrupts[0];

                Cpu.SwitchesPerSecond =
                    (NewInterrupts[i].ContextSwitches - Last[i].ContextSwitches) / Seconds;
                Cpu.DpcsPerSecond = (NewInterrupts[i].DpcCount - Last[i].DpcCount) / Seconds;
                SwitchesPerSecond += Cpu.SwitchesPerSecond;
            }

            if (HasIdleCycles && m_LastIdleCycles.size() == Count &&
                IdleCycles[i] >= m_LastIdleCycles[i])
            {
                Cpu.IdleCyclesPerSecond = (double)(IdleCycles[i] - m_LastIdleCycles[i]) / Seconds;
            }
            else
            {
                Cpu.IdleCyclesPerSecond = 0;
            }
        }

        m_ElapsedTime = AllTime;
        Load = Percent(AllTime - AllIdle, AllTime);
        Kernel = Least(Percent(AllKernel - AllIdle, AllTime), Load);
        LoadHistory.Push(Load);
        KernelHistory.Push(Kernel);
        SwitchHistory.Push(SwitchesPerSecond);
    }

    m_LastTimes.swap(Times);
    if (HasInterrupts)
        m_LastInterrupts.swap(Interrupts);
    if (HasIdleCycles)
        m_LastIdleCycles.swap(IdleCycles);
    else
        m_LastIdleCycles.clear();
}

void
SystemSampler::SamplePerformance(
    _In_ double Seconds)
{
    std::vector<UCHAR> Buffer(PERFORMANCE_BUFFER_SIZE);
    PSYSTEM_PERFORMANCE_INFORMATION New = (PSYSTEM_PERFORMANCE_INFORMATION)&Buffer[0];

    if (!NT_SUCCESS(NtQuerySystemInformation(SystemPerformanceInformation, New,
                                             (ULONG)Buffer.size(), NULL)))
    {
        return;
    }

    Memory.Available = (ULONG64)New->AvailablePages * m_PageSize;
    Memory.Cached = (ULONG64)New->ResidentSystemCachePage * m_PageSize;
    Memory.Committed = (ULONG64)New->CommittedPages * m_PageSize;
    Memory.CommitLimit = (ULONG64)New->CommitLimit * m_PageSize;
    Memory.PagedPool = (ULONG64)New->PagedPoolPages * m_PageSize;
    Memory.NonPagedPool = (ULONG64)New->NonPagedPoolPages * m_PageSize;

    if (Seconds > 0 && !m_LastPerformance.empty())
    {
        PSYSTEM_PERFORMANCE_INFORMATION Old =
            (PSYSTEM_PERFORMANCE_INFORMATION)&m_LastPerformance[0];

        Memory.FaultsPerSecond = (New->PageFaultCount - Old->PageFaultCount) / Seconds;
        Io.ReadBytes = (double)(New->IoReadTransferCount.QuadPart -
                                Old->IoReadTransferCount.QuadPart) / Seconds;
        Io.WriteBytes = (double)(New->IoWriteTransferCount.QuadPart -
                                 Old->IoWriteTransferCount.QuadPart) / Seconds;
        MemoryHistory.Push(Percent(Memory.Total - Memory.Available, Memory.Total));
    }

    m_LastPerformance.swap(Buffer);
}

/** Opens a device for queries only, which needs no rights to its data. */
static
HANDLE
OpenDevice(
    _In_ const std::wstring& Name)
{
    return CreateFileW((L"\\\\.\\" + Name).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, 0, NULL);
}

static
HANDLE
OpenDisk(
    _In_ ULONG Number)
{
    WCHAR Name[32];

    wsprintfW(Name, L"PhysicalDrive%lu", Number);
    return OpenDevice(Name);
}

static
std::wstring
QueryDiskModel(
    _In_ HANDLE Disk)
{
    STORAGE_PROPERTY_QUERY Query = {};
    UCHAR Buffer[1024] = {};
    PSTORAGE_DEVICE_DESCRIPTOR Descriptor = (PSTORAGE_DEVICE_DESCRIPTOR)Buffer;
    std::wstring Model;
    DWORD Length;

    Query.PropertyId = StorageDeviceProperty;
    Query.QueryType = PropertyStandardQuery;
    if (!DeviceIoControl(Disk, IOCTL_STORAGE_QUERY_PROPERTY, &Query, sizeof(Query), Buffer,
                         sizeof(Buffer) - 1, &Length, NULL))
    {
        return Model;
    }

    if (Descriptor->ProductIdOffset && Descriptor->ProductIdOffset < sizeof(Buffer))
    {
        for (PCSTR Text = (PCSTR)Buffer + Descriptor->ProductIdOffset; *Text; Text++)
            Model += (WCHAR)(UCHAR)*Text;
    }
    Model.erase(0, Model.find_first_not_of(L' '));
    Model.erase(Model.find_last_not_of(L' ') + 1);
    return Model;
}

/** Adds new disks and finds out which drive letters are on them. */
void
SystemSampler::FindDisks()
{
    std::map<ULONG, DISK_STATE>::iterator Item;
    WCHAR Windows[MAX_PATH] = L"", Root[] = L"A:\\";
    DWORD Drives = GetLogicalDrives();
    UCHAR Geometry[256];
    HANDLE Device;
    DWORD Length;

    for (ULONG Number = 0; Number < MAX_DISKS; Number++)
    {
        if (Disks.find(Number) != Disks.end())
            continue;
        Device = OpenDisk(Number);
        if (Device == INVALID_HANDLE_VALUE)
            continue;

        DISK_STATE Disk = DISK_STATE();
        Disk.Model = QueryDiskModel(Device);
        if (DeviceIoControl(Device, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, NULL, 0, Geometry,
                            sizeof(Geometry), &Length, NULL))
        {
            Disk.Size = ((PDISK_GEOMETRY_EX)Geometry)->DiskSize.QuadPart;
        }
        CloseHandle(Device);
        Disks[Number] = Disk;
    }

    for (Item = Disks.begin(); Item != Disks.end(); ++Item)
    {
        Item->second.Letters.clear();
        Item->second.IsSystem = FALSE;
    }

    /* A and B are floppy drives, which would start to spin */
    GetWindowsDirectoryW(Windows, _countof(Windows));
    for (int i = 2; i < 26; i++)
    {
        STORAGE_DEVICE_NUMBER Number;
        UINT Type;

        Root[0] = (WCHAR)(L'A' + i);
        if (!(Drives & (1 << i)))
            continue;
        Type = GetDriveTypeW(Root);
        if (Type != DRIVE_FIXED && Type != DRIVE_REMOVABLE)
            continue;

        Device = OpenDevice(std::wstring(Root, 2));
        if (Device == INVALID_HANDLE_VALUE)
            continue;
        if (DeviceIoControl(Device, IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, &Number,
                            sizeof(Number), &Length, NULL) &&
            Number.DeviceType == FILE_DEVICE_DISK)
        {
            Item = Disks.find(Number.DeviceNumber);
            if (Item != Disks.end())
            {
                if (!Item->second.Letters.empty())
                    Item->second.Letters += L' ';
                Item->second.Letters.append(Root, 2);
                Item->second.IsSystem |= (towupper(Windows[0]) == Root[0]);
            }
        }
        CloseHandle(Device);
    }
}

void
SystemSampler::SampleDisks()
{
    std::map<ULONG, DISK_STATE>::iterator Item, Next;

    if (!m_DiskAge)
    {
        FindDisks();
        m_DiskAge = DISK_SEARCH_PERIOD;
    }
    m_DiskAge--;

    for (Item = Disks.begin(); Item != Disks.end(); Item = Next)
    {
        DISK_STATE& Disk = Item->second;
        DISK_PERFORMANCE Performance = {};
        DISK_TOTALS New = {};
        HANDLE Device = OpenDisk(Item->first);
        DWORD Length;
        BOOL IsKnown;

        Next = Item;
        ++Next;
        if (Device == INVALID_HANDLE_VALUE)
        {
            Disks.erase(Item);
            continue;
        }

        IsKnown = DeviceIoControl(Device, IOCTL_DISK_PERFORMANCE, NULL, 0, &Performance,
                                  sizeof(Performance), &Length, NULL);
        CloseHandle(Device);

        New.QueryTime = Performance.QueryTime.QuadPart;
        New.IdleTime = Performance.IdleTime.QuadPart;
        New.TransferTime = Performance.ReadTime.QuadPart + Performance.WriteTime.QuadPart;
        New.BytesRead = Performance.BytesRead.QuadPart;
        New.BytesWritten = Performance.BytesWritten.QuadPart;
        New.Reads = Performance.ReadCount;
        New.Writes = Performance.WriteCount;

        if (IsKnown && Disk.HasTotals && New.QueryTime > Disk.Totals.QueryTime)
        {
            const DISK_TOTALS& Old = Disk.Totals;
            LONGLONG Elapsed = New.QueryTime - Old.QueryTime;
            double Seconds = Elapsed / 10000000.0;
            ULONG Reads = New.Reads - Old.Reads, Writes = New.Writes - Old.Writes;

            Disk.Active = Percent(Elapsed - (New.IdleTime - Old.IdleTime), Elapsed);
            Disk.ResponseTime = (Reads + Writes) ? (New.TransferTime - Old.TransferTime) /
                                                   10000.0 / (Reads + Writes) : 0;
            Disk.ReadBytes = (New.BytesRead - Old.BytesRead) / Seconds;
            Disk.WriteBytes = (New.BytesWritten - Old.BytesWritten) / Seconds;
            Disk.Reads = Reads / Seconds;
            Disk.Writes = Writes / Seconds;
            Disk.QueueDepth = Performance.QueueDepth;
            Disk.ActiveHistory.Push(Disk.Active);
            Disk.RateHistory.Push(Disk.ReadBytes + Disk.WriteBytes);
            Disk.WriteHistory.Push(Disk.WriteBytes);
        }
        Disk.Totals = New;
        Disk.HasTotals = IsKnown;
    }
}

std::wstring
SystemSampler::LookupUser(
    _In_ HANDLE Process,
    _Out_ PBOOL IsSystemAccount)
{
    union
    {
        TOKEN_USER User;
        UCHAR Bytes[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    } Buffer;
    WCHAR Name[256], Domain[256];
    DWORD Length, NameLength = _countof(Name), DomainLength = _countof(Domain);
    std::wstring Result;
    SID_NAME_USE Use;
    PWSTR SidText;
    HANDLE Token;
    BOOL HasUser;

    *IsSystemAccount = FALSE;
    if (!OpenProcessToken(Process, TOKEN_QUERY, &Token))
        return Result;

    HasUser = GetTokenInformation(Token, TokenUser, &Buffer, sizeof(Buffer), &Length);
    CloseHandle(Token);
    if (!HasUser)
        return Result;

    *IsSystemAccount = IsWellKnownSid(Buffer.User.User.Sid, WinLocalSystemSid) ||
                       IsWellKnownSid(Buffer.User.User.Sid, WinLocalServiceSid) ||
                       IsWellKnownSid(Buffer.User.User.Sid, WinNetworkServiceSid);

    if (!ConvertSidToStringSidW(Buffer.User.User.Sid, &SidText))
        return Result;

    std::wstring Key = SidText;
    LocalFree(SidText);

    /* Account lookups are slow, so each SID is looked up once */
    std::map<std::wstring, std::wstring>::iterator Known = m_Users.find(Key);
    if (Known != m_Users.end())
        return Known->second;

    if (LookupAccountSidW(NULL, Buffer.User.User.Sid, Name, &NameLength, Domain, &DomainLength,
                          &Use))
    {
        Result = Name;
    }
    else
    {
        Result = Key;
    }
    m_Users[Key] = Result;
    return Result;
}

void
SystemSampler::DescribeProcess(
    _Inout_ PPROCESS_STATE Process)
{
    WCHAR Path[MAX_PATH * 2];
    DWORD Length = _countof(Path);
    HANDLE Handle;

    /* The idle and the system process have no image or token of interest */
    if (Process->ProcessId <= 4)
    {
        Process->IsSystemAccount = TRUE;
        Process->User = L"SYSTEM";
        return;
    }

    Handle = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, Process->ProcessId);
    if (!Handle)
        Handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, Process->ProcessId);
    if (!Handle)
    {
        Process->IsSystemAccount = (Process->SessionId == 0);
        return;
    }

    if (QueryFullProcessImageNameW(Handle, 0, Path, &Length))
        Process->Path = Path;
    Process->User = LookupUser(Handle, &Process->IsSystemAccount);
    CloseHandle(Handle);
}

void
SystemSampler::SampleProcesses(
    _In_ double Seconds,
    _In_ BOOL WantDetails)
{
    std::map<ULONG, PROCESS_STATE>::iterator Item;
    PSYSTEM_PROCESS_INFORMATION Info;
    ULONG Length = 0, Offset = 0;
    NTSTATUS Status;

    Changes.clear();
    if (m_ProcessBuffer.empty())
        m_ProcessBuffer.resize(PROCESS_BUFFER_SLACK);

    for (;;)
    {
        Status = NtQuerySystemInformation(SystemProcessInformation, &m_ProcessBuffer[0],
                                          (ULONG)m_ProcessBuffer.size(), &Length);
        if (Status != STATUS_INFO_LENGTH_MISMATCH)
            break;
        m_ProcessBuffer.resize(Most((size_t)Length, m_ProcessBuffer.size()) + PROCESS_BUFFER_SLACK);
    }
    if (!NT_SUCCESS(Status))
        return;

    for (Item = Processes.begin(); Item != Processes.end(); ++Item)
        Item->second.IsSeen = FALSE;

    ThreadCount = 0;
    HandleCount = 0;
    do
    {
        Info = (PSYSTEM_PROCESS_INFORMATION)&m_ProcessBuffer[Offset];
        Offset += Info->NextEntryOffset;

        ULONG ProcessId = HandleToUlong(Info->UniqueProcessId);
        ULONG64 CpuTime = Info->KernelTime.QuadPart + Info->UserTime.QuadPart;
        ULONG64 IoBytes = Info->ReadTransferCount.QuadPart + Info->WriteTransferCount.QuadPart;
        BOOL IsNew;

        ThreadCount += Info->NumberOfThreads;
        HandleCount += Info->HandleCount;

        /* A process id can be used again, the creation time tells them apart */
        Item = Processes.find(ProcessId);
        if (Item != Processes.end() && Item->second.CreateTime != Info->CreateTime.QuadPart)
        {
            PROCESS_CHANGE Change = { FALSE, ProcessId, Item->second.ParentId, Item->second.Name };

            Changes.push_back(Change);
            Processes.erase(Item);
            Item = Processes.end();
        }

        IsNew = (Item == Processes.end());
        PROCESS_STATE& Process = Processes[ProcessId];
        if (IsNew)
        {
            Process = PROCESS_STATE();
            Process.ProcessId = ProcessId;
            Process.ParentId = HandleToUlong(Info->InheritedFromUniqueProcessId);
            Process.SessionId = Info->SessionId;
            Process.CreateTime = Info->CreateTime.QuadPart;
            Process.CpuTime = m_HasProcesses ? 0 : CpuTime;
            Process.IoBytes = m_HasProcesses ? 0 : IoBytes;

            if (Info->ImageName.Buffer)
                Process.Name.assign(Info->ImageName.Buffer, Info->ImageName.Length / sizeof(WCHAR));
            else
                Process.Name = ProcessId ? L"System" : L"System Idle Process";
            DescribeProcess(&Process);

            if (m_HasProcesses)
            {
                PROCESS_CHANGE Change = { TRUE, ProcessId, Process.ParentId, Process.Name };
                Changes.push_back(Change);
            }
        }

        if (Seconds > 0 || !m_HasProcesses)
        {
            Process.CpuDelta = (CpuTime > Process.CpuTime) ? CpuTime - Process.CpuTime : 0;
        }
        if (Seconds > 0)
        {
            /* Late clock ticks are missing in both times, so don't divide by the wall time */
            Process.Cpu = Percent((LONGLONG)Process.CpuDelta, m_ElapsedTime);
            Process.IoRate = (IoBytes > Process.IoBytes) ?
                             (double)(IoBytes - Process.IoBytes) / Seconds : 0;
        }
        if (Seconds > 0 || !m_HasProcesses)
        {
            Process.CpuTime = CpuTime;
            Process.IoBytes = IoBytes;
        }
        Process.Threads = Info->NumberOfThreads;
        Process.Handles = Info->HandleCount;
        Process.BasePriority = Info->BasePriority;
        Process.WorkingSet = Info->WorkingSetSize;
        Process.PrivateBytes = Info->PrivatePageCount;
        Process.IsSeen = TRUE;

        if (WantDetails && ProcessId > 4)
        {
            HANDLE Handle = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, ProcessId);
            ULONG_PTR SystemMask;

            if (Handle)
            {
                Process.PriorityClass = GetPriorityClass(Handle);
                if (!GetProcessAffinityMask(Handle, &Process.Affinity, &SystemMask))
                    Process.Affinity = 0;
                CloseHandle(Handle);
            }
        }
    } while (Info->NextEntryOffset);

    for (Item = Processes.begin(); Item != Processes.end();)
    {
        if (Item->second.IsSeen)
        {
            ++Item;
            continue;
        }

        PROCESS_CHANGE Change = { FALSE, Item->first, Item->second.ParentId, Item->second.Name };
        Changes.push_back(Change);
        Processes.erase(Item++);
    }
    m_HasProcesses = TRUE;
}

PPROCESS_STATE
SystemSampler::FindProcess(
    _In_ ULONG ProcessId)
{
    std::map<ULONG, PROCESS_STATE>::iterator Item = Processes.find(ProcessId);

    return (Item == Processes.end()) ? NULL : &Item->second;
}

#include "WindowInfoMonitor.h"
#include <QThread>
#include <cmath>
#include <algorithm>
#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
typedef LONG NTSTATUS;
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)
#define ProcessVmCounters 3
typedef struct _VM_COUNTERS_EX2 {
    SIZE_T PeakVirtualSize;
    SIZE_T VirtualSize;
    ULONG PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
    SIZE_T PrivateUsage;
    SIZE_T PrivateWorkingSetSize;
    ULONGLONG SharedCommitUsage;
} VM_COUNTERS_EX2;
typedef NTSTATUS(NTAPI* PFN_NtQueryInformationProcess)(
    HANDLE ProcessHandle,
    ULONG ProcessInformationClass,
    PVOID ProcessInformation,
    ULONG ProcessInformationLength,
    PULONG ReturnLength
);
#elif defined(Q_OS_LINUX)
#include <unistd.h>
#include <fstream>
#include <string>
#include <cstdio>
#include <time.h>
#elif defined(Q_OS_MAC)
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <libproc.h>
#include <sys/sysctl.h>
#include <unistd.h>
#endif
namespace {
#if defined(Q_OS_WIN)
    uint64_t getWindowsPrivateWorkingSet() {
        static PFN_NtQueryInformationProcess pfnNtQueryInfo = nullptr;
        static bool initialized = false;
        if (!initialized) {
            HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
            if (hNtdll) {
                pfnNtQueryInfo = reinterpret_cast<PFN_NtQueryInformationProcess>(
                    GetProcAddress(hNtdll, "NtQueryInformationProcess")
                );
            }
            initialized = true;
        }
        if (pfnNtQueryInfo) {
            VM_COUNTERS_EX2 vmCounters = {};
            NTSTATUS status = pfnNtQueryInfo(
                GetCurrentProcess(),
                ProcessVmCounters,
                &vmCounters,
                sizeof(vmCounters),
                nullptr
            );
            if (status == STATUS_SUCCESS && vmCounters.PrivateWorkingSetSize > 0) {
                return static_cast<uint64_t>(vmCounters.PrivateWorkingSetSize);
            }
        }
        PROCESS_MEMORY_COUNTERS_EX pmc = {};
        if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
            return static_cast<uint64_t>(pmc.WorkingSetSize);
        }
        return 0;
    }
    bool getCurrentProcessCpuTime100ns(uint64_t& cpuTime) {
        FILETIME creationTime{};
        FILETIME exitTime{};
        FILETIME kernelTime{};
        FILETIME userTime{};
        if (!GetProcessTimes(GetCurrentProcess(), &creationTime, &exitTime, &kernelTime, &userTime)) {
            cpuTime = 0;
            return false;
        }
        ULARGE_INTEGER kernelValue, userValue;
        kernelValue.LowPart = kernelTime.dwLowDateTime;
        kernelValue.HighPart = kernelTime.dwHighDateTime;
        userValue.LowPart = userTime.dwLowDateTime;
        userValue.HighPart = userTime.dwHighDateTime;
        cpuTime = kernelValue.QuadPart + userValue.QuadPart;
        return true;
    }
#elif defined(Q_OS_MAC)
    void calculateNanosecondsPerMachTick(uint64_t& numer, uint64_t& denom) {
#ifdef __x86_64__
        int ret = 0;
        size_t size = sizeof(ret);
        if (sysctlbyname("sysctl.proc_translated", &ret, &size, nullptr, 0) == 0 && ret != 0) {
            numer = 125;
            denom = 3;
            return;
        }
#endif
        mach_timebase_info_data_t info;
        if (mach_timebase_info(&info) == KERN_SUCCESS) {
            numer = info.numer;
            denom = info.denom;
            return;
        }
        numer = 1;
        denom = 1;
    }
    uint64_t machTicksToNanoseconds(uint64_t machTicks, uint64_t numer, uint64_t denom) {
        uint64_t ticksQuot = machTicks / denom;
        uint64_t ticksRem  = machTicks % denom;
        uint64_t part1 = ticksQuot * numer;
        uint64_t part2 = (ticksRem * numer) / denom;
        return part1 + part2;
    }
#endif
}
WindowInfoMonitor::WindowInfoMonitor(QObject *parent)
    : QObject(parent)
{
    m_numCores = QThread::idealThreadCount();
    if (m_numCores <= 0) m_numCores = 1;
#if defined(Q_OS_WIN)
    DWORD logicalCount = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    m_numLogicalProcessors = (logicalCount > 0) ? logicalCount : 1;
#elif defined(Q_OS_LINUX)
    m_pageSize = sysconf(_SC_PAGESIZE);
    if (m_pageSize <= 0) m_pageSize = 4096;
#elif defined(Q_OS_MAC)
    m_clkTck = sysconf(_SC_CLK_TCK);
    if (m_clkTck <= 0) m_clkTck = 100;
    calculateNanosecondsPerMachTick(m_timebaseNumer, m_timebaseDenom);
#endif
    connect(&m_timer, &QTimer::timeout, this, &WindowInfoMonitor::onSampleTimeout);
}
void WindowInfoMonitor::start(int intervalMs) {
    sampleProcessMetrics();
    m_timer.start(intervalMs);
}
void WindowInfoMonitor::stop() {
    m_timer.stop();
}
void WindowInfoMonitor::onSampleTimeout() {
    ProcessHardwareMetrics metrics = sampleProcessMetrics();
    emit metricsUpdated(metrics);
}
QString WindowInfoMonitor::formatMemorySize(uint64_t bytes) {
    double b = static_cast<double>(bytes);
    constexpr double KB = 1024.0;
    constexpr double MB = 1024.0 * 1024.0;
    constexpr double GB = 1024.0 * 1024.0 * 1024.0;
    constexpr double TB = 1024.0 * 1024.0 * 1024.0 * 1024.0;
    if (b < MB) {
        return QString("%1 KB").arg(b / KB, 0, 'f', 1);
    } else if (b < GB) {
        return QString("%1 MB").arg(b / MB, 0, 'f', 1);
    } else if (b < TB) {
        return QString("%1 GB").arg(b / GB, 0, 'f', 2);
    } else {
        return QString("%1 TB").arg(b / TB, 0, 'f', 2);
    }
}
ProcessHardwareMetrics WindowInfoMonitor::sampleProcessMetrics() {
    ProcessHardwareMetrics metrics;
#if defined(Q_OS_WIN)
    metrics.memoryBytes = getWindowsPrivateWorkingSet();
    uint64_t currentProcessCpuTime = 0;
    if (!getCurrentProcessCpuTime100ns(currentProcessCpuTime)) {
        metrics.cpuPercent = 0.0;
    } else {
        auto now = std::chrono::steady_clock::now();
        if (m_cpuSampleInitialized) {
            const double wallSeconds = std::chrono::duration<double>(now - m_lastCpuSampleTime).count();
            if (wallSeconds > 0.0 && currentProcessCpuTime >= m_lastProcessCpuTime) {
                const uint64_t deltaCpu = currentProcessCpuTime - m_lastProcessCpuTime;
                const double cpuSeconds = static_cast<double>(deltaCpu) / 10'000'000.0;
                const double cpuPercent = cpuSeconds / (wallSeconds * static_cast<double>(m_numLogicalProcessors)) * 100.0;
                metrics.cpuPercent = std::clamp(cpuPercent, 0.0, 100.0);
            } else {
                metrics.cpuPercent = 0.0;
            }
        } else {
            metrics.cpuPercent = 0.0;
            m_cpuSampleInitialized = true;
        }
        m_lastProcessCpuTime = currentProcessCpuTime;
        m_lastCpuSampleTime = now;
    }
#elif defined(Q_OS_LINUX)
    FILE* statmFile = fopen("/proc/self/statm", "r");
    if (statmFile) {
        unsigned long dummyVirt = 0;
        unsigned long resPages = 0;
        if (fscanf(statmFile, "%lu %lu", &dummyVirt, &resPages) == 2) {
            metrics.memoryBytes = static_cast<uint64_t>(resPages) * static_cast<uint64_t>(m_pageSize);
        }
        fclose(statmFile);
    }
    uint64_t totalSystemTicks = 0;
    std::ifstream statSysFile("/proc/stat");
    std::string line;
    if (statSysFile.is_open() && std::getline(statSysFile, line)) {
        if (line.rfind("cpu ", 0) == 0) {
            unsigned long long user = 0, nice = 0, system = 0, idle = 0;
            unsigned long long iowait = 0, irq = 0, softirq = 0, steal = 0;
            if (sscanf(line.c_str() + 3, "%llu %llu %llu %llu %llu %llu %llu %llu",
                       &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal) >= 4) {
                totalSystemTicks = user + nice + system + idle + iowait + irq + softirq + steal;
            }
        }
    }
    uint64_t totalProcessTicks = 0;
    std::ifstream statProcFile("/proc/self/stat");
    if (statProcFile.is_open() && std::getline(statProcFile, line)) {
        size_t rParen = line.rfind(')');
        if (rParen != std::string::npos && rParen + 2 < line.size()) {
            const char* ptr = line.c_str() + rParen + 2;
            unsigned long long utime = 0, stime = 0;
            if (sscanf(ptr, "%*c %*d %*d %*d %*d %*d %*u %*lu %*lu %*lu %*lu %llu %llu",
                       &utime, &stime) == 2) {
                totalProcessTicks = utime + stime;
            }
        }
    }
    if (m_linuxInitialized && totalSystemTicks > m_lastSystemTicks && totalProcessTicks >= m_lastProcessTicks) {
        uint64_t deltaSystem = totalSystemTicks - m_lastSystemTicks;
        uint64_t deltaProcess = totalProcessTicks - m_lastProcessTicks;
        double cpuPercent = (static_cast<double>(deltaProcess) * 100.0) / static_cast<double>(deltaSystem);
        metrics.cpuPercent = std::clamp(cpuPercent, 0.0, 100.0);
    } else {
        metrics.cpuPercent = 0.0;
        m_linuxInitialized = true;
    }
    m_lastSystemTicks = totalSystemTicks;
    m_lastProcessTicks = totalProcessTicks;
#elif defined(Q_OS_MAC)
    struct proc_taskinfo pti;
    if (proc_pidinfo(getpid(), PROC_PIDTASKINFO, 0, &pti, sizeof(pti)) == sizeof(pti)) {
        metrics.memoryBytes = pti.pti_resident_size;
        uint64_t userTimeNs = machTicksToNanoseconds(pti.pti_total_user, m_timebaseNumer, m_timebaseDenom);
        uint64_t systemTimeNs = machTicksToNanoseconds(pti.pti_total_system, m_timebaseNumer, m_timebaseDenom);
        uint64_t totalProcNs = userTimeNs + systemTimeNs;
        host_cpu_load_info_data_t cpuLoad;
        mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
        uint64_t totalSystemTicks = 0;
        if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, reinterpret_cast<host_info_t>(&cpuLoad), &count) == KERN_SUCCESS) {
            for (int i = 0; i < CPU_STATE_MAX; ++i) {
                totalSystemTicks += cpuLoad.cpu_ticks[i];
            }
        }
        if (m_macInitialized && totalSystemTicks > m_lastSystemTicks && totalProcNs >= m_lastProcessTimeNs) {
            uint64_t deltaSystemTicks = totalSystemTicks - m_lastSystemTicks;
            uint64_t deltaProcNs = totalProcNs - m_lastProcessTimeNs;
            double timeIntervalNs = (static_cast<double>(deltaSystemTicks) * (1e9 / static_cast<double>(m_clkTck)))
                                    / static_cast<double>(m_numCores);
            if (timeIntervalNs > 0.0) {
                double cpuPercent = (static_cast<double>(deltaProcNs) / timeIntervalNs) * 100.0;
                metrics.cpuPercent = std::clamp(cpuPercent, 0.0, static_cast<double>(m_numCores) * 100.0);
            }
        } else {
            metrics.cpuPercent = 0.0;
            m_macInitialized = true;
        }
        m_lastSystemTicks = totalSystemTicks;
        m_lastProcessTimeNs = totalProcNs;
    } else {
        metrics.cpuPercent = 0.0;
    }
#endif
    metrics.formattedCpu = QString("%1%").arg(metrics.cpuPercent, 0, 'f', 1);
    metrics.formattedMemory = formatMemorySize(metrics.memoryBytes);
    return metrics;
}
#pragma once
#include <windows.h>
#include <psapi.h>
#include <string>

class PerfMonitor {
public:
    // 初期化
    static void Init() {
        SYSTEM_INFO sysInfo;
        GetSystemInfo(&sysInfo);
        numProcessors_ = sysInfo.dwNumberOfProcessors;

        FILETIME ftSysIdle, ftSysKernel, ftSysUser;
        GetSystemTimes(&ftSysIdle, &ftSysKernel, &ftSysUser);
        lastSysKernel_ = FileTimeToInt64(ftSysKernel);
        lastSysUser_ = FileTimeToInt64(ftSysUser);

        FILETIME ftCreation, ftExit, ftKernel, ftUser;
        GetProcessTimes(GetCurrentProcess(), &ftCreation, &ftExit, &ftKernel, &ftUser);
        lastProcKernel_ = FileTimeToInt64(ftKernel);
        lastProcUser_ = FileTimeToInt64(ftUser);
    }

    // 前回の値を保持
    static inline ULONGLONG lastSysKernel = 0;
    static inline ULONGLONG lastSysUser = 0;
    static inline ULONGLONG lastProcKernel = 0;
    static inline ULONGLONG lastProcUser = 0;
    static inline int numProcessors = 1;

    static double GetProcessCpuUsage() {
        FILETIME ftSysIdle, ftSysKernel, ftSysUser;
        if (!GetSystemTimes(&ftSysIdle, &ftSysKernel, &ftSysUser)) return -1.0;

        FILETIME ftCreation, ftExit, ftKernel, ftUser;
        if (!GetProcessTimes(GetCurrentProcess(), &ftCreation, &ftExit, &ftKernel, &ftUser)) return -1.0;

        ULONGLONG sysKernel = FileTimeToInt64(ftSysKernel);
        ULONGLONG sysUser = FileTimeToInt64(ftSysUser);
        ULONGLONG procKernel = FileTimeToInt64(ftKernel);
        ULONGLONG procUser = FileTimeToInt64(ftUser);

        ULONGLONG sysDiff = (sysKernel - lastSysKernel) + (sysUser - lastSysUser);
        ULONGLONG procDiff = (procKernel - lastProcKernel) + (procUser - lastProcUser);

        lastSysKernel = sysKernel;
        lastSysUser = sysUser;
        lastProcKernel = procKernel;
        lastProcUser = procUser;

        if (sysDiff == 0) return 0.0;

        double cpuPercent = (double)procDiff / (double)sysDiff * 100.0 * numProcessors;
        if (cpuPercent < 0.0) cpuPercent = 0.0;
        if (cpuPercent > 100.0) cpuPercent = 100.0;

        return cpuPercent;
    }

    // メモリ使用量 [MB] を返す
    static double GetMemoryUsageMB() {
        PROCESS_MEMORY_COUNTERS_EX pmc;
        if (GetProcessMemoryInfo(GetCurrentProcess(),
            (PROCESS_MEMORY_COUNTERS*)&pmc,
            sizeof(pmc))) {
            return static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
        }
        return 0.0;
    }

private:
    static inline DWORD numProcessors_ = 1;
    static inline ULONGLONG lastSysKernel_ = 0;
    static inline ULONGLONG lastSysUser_ = 0;
    static inline ULONGLONG lastProcKernel_ = 0;
    static inline ULONGLONG lastProcUser_ = 0;

    static ULONGLONG FileTimeToInt64(const FILETIME& ft) {
        return (static_cast<ULONGLONG>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    }
};

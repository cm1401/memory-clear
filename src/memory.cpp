#include "app.h"

#include <psapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <set>
#include <thread>
#include <vector>

namespace {

constexpr std::uint64_t MB = 1024ull * 1024ull;

std::wstring ToLower(const std::wstring& input) {
    std::wstring out = input;
    if (!out.empty()) {
        CharLowerBuffW(&out[0], static_cast<DWORD>(out.size()));
    }
    return out;
}

std::wstring StripExe(const std::wstring& name) {
    if (name.size() > 4) {
        std::wstring tail = name.substr(name.size() - 4);
        if (_wcsicmp(tail.c_str(), L".exe") == 0) {
            return name.substr(0, name.size() - 4);
        }
    }
    return name;
}

const std::set<std::wstring>& CriticalNames() {
    static const std::set<std::wstring> names = {
        L"system",
        L"system idle process",
        L"registry",
        L"memory compression",
        L"secure system",
        L"csrss",
        L"wininit",
        L"services",
        L"lsass",
        L"smss",
        L"winlogon",
        L"fontdrvhost",
        L"dwm",
        L"audiodg",
        L"msmpeng",
        L"securityhealthservice",
        L"explorer",
    };
    return names;
}

struct WindowPids {
    std::set<DWORD> visible;
    DWORD foreground = 0;
};

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM param) {
    auto* pids = reinterpret_cast<WindowPids*>(param);
    if (IsWindowVisible(hwnd)) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid != 0) {
            pids->visible.insert(pid);
        }
    }
    return TRUE;
}

WindowPids CollectWindowPids() {
    WindowPids result;
    EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&result));
    HWND foreground = GetForegroundWindow();
    if (foreground != nullptr) {
        GetWindowThreadProcessId(foreground, &result.foreground);
    }
    return result;
}

bool EnablePrivilege(const wchar_t* name) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        return false;
    }

    LUID luid = {};
    if (!LookupPrivilegeValueW(nullptr, name, &luid)) {
        CloseHandle(token);
        return false;
    }

    TOKEN_PRIVILEGES privileges = {};
    privileges.PrivilegeCount = 1;
    privileges.Privileges[0].Luid = luid;
    privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    SetLastError(ERROR_SUCCESS);
    BOOL adjusted = AdjustTokenPrivileges(token, FALSE, &privileges, 0, nullptr, nullptr);
    DWORD error = GetLastError();
    CloseHandle(token);
    return adjusted && error == ERROR_SUCCESS;
}

bool PurgeStandbyList() {
    using NtSetSystemInformationFn = LONG(NTAPI*)(ULONG, PVOID, ULONG);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll == nullptr) {
        return false;
    }
    auto setInfo = reinterpret_cast<NtSetSystemInformationFn>(
        GetProcAddress(ntdll, "NtSetSystemInformation"));
    if (setInfo == nullptr) {
        return false;
    }
    if (!EnablePrivilege(L"SeProfileSingleProcessPrivilege")) {
        return false;
    }

    // SystemMemoryListInformation = 0x50, MemoryPurgeStandbyList = 4
    ULONG command = 4;
    LONG status = setInfo(0x50, &command, sizeof(command));
    return status >= 0;
}

bool FlushSystemFileCache() {
    if (!EnablePrivilege(L"SeIncreaseQuotaPrivilege")) {
        return false;
    }
    // SIZE_T(-1), SIZE_T(-1) requests Windows to flush and reset the cache.
    return SetSystemFileCacheSize(static_cast<SIZE_T>(-1),
                                  static_cast<SIZE_T>(-1), 0) != FALSE;
}

}  // namespace

bool IsAdministrator() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    TOKEN_ELEVATION elevation = {};
    DWORD size = sizeof(elevation);
    BOOL ok = GetTokenInformation(token, TokenElevation, &elevation, size, &size);
    CloseHandle(token);
    return ok && elevation.TokenIsElevated != 0;
}

MemoryStats ReadMemoryStats() {
    MemoryStats stats;

    MEMORYSTATUSEX memory = {};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        stats.totalPhys = memory.ullTotalPhys;
        stats.availPhys = memory.ullAvailPhys;
        stats.usedPhys = stats.totalPhys > stats.availPhys
                             ? stats.totalPhys - stats.availPhys
                             : 0;
        stats.loadPercent = static_cast<int>(memory.dwMemoryLoad);
    }

    PERFORMANCE_INFORMATION performance = {};
    if (GetPerformanceInfo(&performance, sizeof(performance))) {
        const std::uint64_t pageSize = static_cast<std::uint64_t>(performance.PageSize);
        stats.commitTotal = static_cast<std::uint64_t>(performance.CommitTotal) * pageSize;
        stats.commitLimit = static_cast<std::uint64_t>(performance.CommitLimit) * pageSize;
        stats.systemCache = static_cast<std::uint64_t>(performance.SystemCache) * pageSize;
        stats.processCount = performance.ProcessCount;
        stats.threadCount = performance.ThreadCount;
        stats.handleCount = performance.HandleCount;
    }

    if (stats.totalPhys > 0) {
        stats.loadPercent = static_cast<int>(
            (stats.usedPhys * 100 + stats.totalPhys / 2) / stats.totalPhys);
    }
    return stats;
}

std::vector<ProcessInfo> ReadProcessList(std::size_t maxCount) {
    std::vector<ProcessInfo> list;
    WindowPids windowPids = CollectWindowPids();
    const DWORD currentPid = GetCurrentProcessId();

    DWORD currentSession = 0;
    ProcessIdToSessionId(currentPid, &currentSession);

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return list;
    }

    PROCESSENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    if (!Process32FirstW(snapshot, &entry)) {
        CloseHandle(snapshot);
        return list;
    }

    do {
        if (entry.th32ProcessID == 0) {
            continue;
        }

        std::wstring exeName = entry.szExeFile;
        std::wstring name = StripExe(exeName);
        std::wstring lower = ToLower(name);

        HANDLE process = OpenProcess(
            PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, entry.th32ProcessID);
        if (process == nullptr) {
            process = OpenProcess(
                PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, entry.th32ProcessID);
        }
        if (process == nullptr) {
            continue;
        }

        PROCESS_MEMORY_COUNTERS_EX counters = {};
        std::uint64_t workingSet = 0;
        if (GetProcessMemoryInfo(
                process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                sizeof(counters))) {
            workingSet = static_cast<std::uint64_t>(counters.WorkingSetSize);
        }
        CloseHandle(process);

        if (workingSet == 0) {
            continue;
        }

        DWORD session = 0;
        ProcessIdToSessionId(entry.th32ProcessID, &session);

        ProcessInfo item;
        item.pid = entry.th32ProcessID;
        item.name = name;
        item.exeName = exeName;
        item.workingSet = workingSet;
        item.visible = windowPids.visible.count(item.pid) != 0;
        item.foreground = windowPids.foreground == item.pid;
        item.critical = item.pid <= 4 || CriticalNames().count(lower) != 0;
        item.current = item.pid == currentPid;
        item.otherSession = session != currentSession;
        list.push_back(std::move(item));
    } while (Process32NextW(snapshot, &entry));

    CloseHandle(snapshot);

    std::sort(list.begin(), list.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
        return a.workingSet > b.workingSet;
    });
    if (list.size() > maxCount) {
        list.resize(maxCount);
    }
    return list;
}

OptimizeResult OptimizeMemory(bool smartMode, bool purgeStandby, bool flushSystemCache,
                              int minWorkingSetMb) {
    OptimizeResult result;
    const auto started = std::chrono::steady_clock::now();

    result.beforeAvail = ReadMemoryStats().availPhys;

    const std::uint64_t minimumWorkingSet =
        static_cast<std::uint64_t>(std::max(0, minWorkingSetMb)) * MB;
    auto processes = ReadProcessList(2000);

    for (const ProcessInfo& item : processes) {
        if (item.pid <= 4 || item.current || item.critical || item.otherSession) {
            continue;
        }
        // 智能模式只跳过当前正在操作的前台程序；强效模式会连前台一起整理。
        if (smartMode && item.foreground) {
            continue;
        }
        if (minimumWorkingSet > 0 && item.workingSet < minimumWorkingSet) {
            continue;
        }

        HANDLE process = OpenProcess(
            PROCESS_QUERY_INFORMATION | PROCESS_SET_QUOTA, FALSE, item.pid);
        if (process == nullptr) {
            process = OpenProcess(
                PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_QUOTA, FALSE, item.pid);
        }
        if (process == nullptr) {
            result.skipped++;
            continue;
        }

        if (EmptyWorkingSet(process)) {
            result.trimmed++;
        } else {
            result.skipped++;
        }
        CloseHandle(process);
    }

    if (purgeStandby || flushSystemCache) {
        if (!IsAdministrator()) {
            result.needsAdmin = true;
        } else {
            if (purgeStandby) {
                if (PurgeStandbyList()) {
                    result.standbyPurged = true;
                } else {
                    result.needsAdmin = true;
                }
            }
            if (flushSystemCache) {
                if (FlushSystemFileCache()) {
                    result.cacheCleared = true;
                } else {
                    result.needsAdmin = true;
                }
            }
        }
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(350));
    result.afterAvail = ReadMemoryStats().availPhys;
    result.freedBytes = result.afterAvail > result.beforeAvail
                            ? result.afterAvail - result.beforeAvail
                            : 0;
    result.ok = true;
    result.seconds = std::chrono::duration<double>(
                         std::chrono::steady_clock::now() - started)
                         .count();
    return result;
}

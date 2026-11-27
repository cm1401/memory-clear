#include "app.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

namespace fs = std::filesystem;

bool CanWriteDirectory(const fs::path& dir) {
    std::error_code error;
    if (!fs::exists(dir, error)) {
        return false;
    }
    const fs::path probe = dir / L".write_test";
    {
        std::ofstream file(probe, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file << "ok";
    }
    fs::remove(probe, error);
    return true;
}

fs::path AppDataDir() {
    wchar_t buffer[MAX_PATH] = {};
    DWORD length = GetEnvironmentVariableW(L"APPDATA", buffer, MAX_PATH);
    fs::path base = length > 0 ? fs::path(buffer) : fs::path(L".");
    fs::path dir = base / L"QingYi";
    std::error_code error;
    fs::create_directories(dir, error);
    if (CanWriteDirectory(dir)) {
        return dir;
    }

    // Portable fallback: keep settings next to the exe if AppData is locked down.
    wchar_t exePath[MAX_PATH * 4] = {};
    DWORD exeLength = GetModuleFileNameW(nullptr, exePath,
                                         static_cast<DWORD>(std::size(exePath)));
    if (exeLength > 0) {
        fs::path fallback = fs::path(exePath).parent_path() / L"QingYiData";
        fs::create_directories(fallback, error);
        if (CanWriteDirectory(fallback)) {
            return fallback;
        }
    }
    return dir;
}

std::string Trim(const std::string& input) {
    std::size_t start = 0;
    while (start < input.size() &&
           (input[start] == ' ' || input[start] == '\t' || input[start] == '\r')) {
        start++;
    }
    std::size_t end = input.size();
    while (end > start &&
           (input[end - 1] == ' ' || input[end - 1] == '\t' || input[end - 1] == '\r')) {
        end--;
    }
    return input.substr(start, end - start);
}

bool ToBool(const std::string& value, bool fallback) {
    if (value == "1" || value == "true" || value == "yes") {
        return true;
    }
    if (value == "0" || value == "false" || value == "no") {
        return false;
    }
    return fallback;
}

int ToInt(const std::string& value, int fallback) {
    char* end = nullptr;
    long parsed = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str()) {
        return fallback;
    }
    return static_cast<int>(parsed);
}

std::wstring ExecutablePath() {
    wchar_t path[MAX_PATH * 4] = {};
    DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    if (length == 0) {
        return L"";
    }
    return std::wstring(path, length);
}

}  // namespace

void LoadSettings(Settings& settings) {
    settings = Settings();
    std::ifstream file(AppDataDir() / L"settings.ini");
    if (!file) {
        return;
    }

    std::string line;
    while (std::getline(file, line)) {
        std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        std::string key = Trim(line.substr(0, equals));
        std::string value = Trim(line.substr(equals + 1));

        if (key == "auto") {
            settings.autoEnabled = ToBool(value, settings.autoEnabled);
        } else if (key == "threshold") {
            settings.threshold = ToInt(value, settings.threshold);
        } else if (key == "interval") {
            settings.intervalMinutes = ToInt(value, settings.intervalMinutes);
        } else if (key == "smart") {
            settings.smartMode = ToBool(value, settings.smartMode);
        } else if (key == "auto_purge") {
            settings.autoPurgeStandby = ToBool(value, settings.autoPurgeStandby);
        } else if (key == "startup") {
            settings.startWithWindows = ToBool(value, settings.startWithWindows);
        } else if (key == "start_min") {
            settings.startMinimized = ToBool(value, settings.startMinimized);
        } else if (key == "close_tray") {
            settings.closeToTray = ToBool(value, settings.closeToTray);
        } else if (key == "min_tray") {
            settings.minimizeToTray = ToBool(value, settings.minimizeToTray);
        } else if (key == "notifications") {
            settings.notifications = ToBool(value, settings.notifications);
        }
    }

    settings.threshold = std::max(50, std::min(95, settings.threshold));
    settings.intervalMinutes = std::max(5, std::min(120, settings.intervalMinutes));
}

bool SaveSettings(const Settings& settings) {
    const fs::path dir = AppDataDir();
    const fs::path target = dir / L"settings.ini";
    const fs::path temporary = dir / L"settings.tmp";

    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    if (!file) {
        return false;
    }
    file << "auto=" << (settings.autoEnabled ? 1 : 0) << "\n";
    file << "threshold=" << settings.threshold << "\n";
    file << "interval=" << settings.intervalMinutes << "\n";
    file << "smart=" << (settings.smartMode ? 1 : 0) << "\n";
    file << "auto_purge=" << (settings.autoPurgeStandby ? 1 : 0) << "\n";
    file << "startup=" << (settings.startWithWindows ? 1 : 0) << "\n";
    file << "start_min=" << (settings.startMinimized ? 1 : 0) << "\n";
    file << "close_tray=" << (settings.closeToTray ? 1 : 0) << "\n";
    file << "min_tray=" << (settings.minimizeToTray ? 1 : 0) << "\n";
    file << "notifications=" << (settings.notifications ? 1 : 0) << "\n";
    file.close();

    std::error_code error;
    fs::rename(temporary, target, error);
    if (error) {
        fs::remove(target, error);
        error.clear();
        fs::rename(temporary, target, error);
    }
    return !error;
}

bool UpdateStartupRegistration(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER,
                        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                        0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS) {
        return false;
    }

    bool ok = false;
    if (enabled) {
        const std::wstring exe = ExecutablePath();
        if (!exe.empty()) {
            const std::wstring command = L"\"" + exe + L"\" --tray";
            ok = RegSetValueExW(
                     key, L"QingYiMemClean", 0, REG_SZ,
                     reinterpret_cast<const BYTE*>(command.c_str()),
                     static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) ==
                 ERROR_SUCCESS;
        }
    } else {
        LONG result = RegDeleteValueW(key, L"QingYiMemClean");
        ok = result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND;
    }
    RegCloseKey(key);
    return ok;
}

void LoadHistory(std::vector<HistoryItem>& history) {
    history.clear();
    std::ifstream file(AppDataDir() / L"history.tsv");
    if (!file) {
        return;
    }

    std::string line;
    while (std::getline(file, line) && history.size() < 40) {
        long long timestamp = 0;
        unsigned long long freed = 0;
        int trimmed = 0;
        int deep = 0;
        int standby = 0;
        int automatic = 0;
        int durationMs = 0;
        if (sscanf(line.c_str(), "%lld\t%llu\t%d\t%d\t%d\t%d\t%d",
                   &timestamp, &freed, &trimmed, &deep, &standby,
                   &automatic, &durationMs) == 7) {
            HistoryItem item;
            item.timestamp = timestamp;
            item.freedBytes = freed;
            item.trimmed = trimmed;
            item.deep = deep != 0;
            item.standby = standby != 0;
            item.automatic = automatic != 0;
            item.durationMs = durationMs;
            history.push_back(item);
        }
    }
    if (history.size() > 20) {
        history.resize(20);
    }
}

void SaveHistory(const std::vector<HistoryItem>& history) {
    const fs::path dir = AppDataDir();
    std::ofstream file(dir / L"history.tsv", std::ios::binary | std::ios::trunc);
    if (!file) {
        return;
    }
    for (const HistoryItem& item : history) {
        file << item.timestamp << '\t' << item.freedBytes << '\t'
             << item.trimmed << '\t' << (item.deep ? 1 : 0) << '\t'
             << (item.standby ? 1 : 0) << '\t' << (item.automatic ? 1 : 0)
             << '\t' << item.durationMs << '\n';
    }
}

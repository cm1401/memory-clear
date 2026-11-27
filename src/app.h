#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

enum class View {
    Overview = 0,
    Settings = 1,
    History = 2,
};

struct Settings {
    bool autoEnabled = true;
    int threshold = 82;
    int intervalMinutes = 20;
    bool smartMode = true;
    bool autoPurgeStandby = false;
    bool startWithWindows = false;
    bool startMinimized = false;
    bool closeToTray = true;
    bool minimizeToTray = false;
    bool notifications = true;
};

struct MemoryStats {
    std::uint64_t totalPhys = 0;
    std::uint64_t availPhys = 0;
    std::uint64_t usedPhys = 0;
    std::uint64_t commitTotal = 0;
    std::uint64_t commitLimit = 0;
    std::uint64_t systemCache = 0;
    int loadPercent = 0;
    DWORD processCount = 0;
    DWORD threadCount = 0;
    DWORD handleCount = 0;
};

struct ProcessInfo {
    DWORD pid = 0;
    std::wstring name;
    std::wstring exeName;
    std::uint64_t workingSet = 0;
    bool visible = false;
    bool foreground = false;
    bool critical = false;
    bool current = false;
    bool otherSession = false;
};

struct OptimizeResult {
    bool ok = false;
    bool needsAdmin = false;
    bool standbyPurged = false;
    bool cacheCleared = false;
    int trimmed = 0;
    int skipped = 0;
    std::uint64_t freedBytes = 0;
    std::uint64_t beforeAvail = 0;
    std::uint64_t afterAvail = 0;
    double seconds = 0.0;
    bool deep = false;
    bool automatic = false;
    std::wstring message;
};

struct HistoryItem {
    long long timestamp = 0;
    std::uint64_t freedBytes = 0;
    int trimmed = 0;
    bool deep = false;
    bool standby = false;
    bool automatic = false;
    int durationMs = 0;
};

struct AppState {
    HINSTANCE inst = nullptr;
    HWND hwnd = nullptr;
    HICON appIcon = nullptr;
    HICON trayIcon = nullptr;

    Settings settings;
    Settings edit;
    View view = View::Overview;

    MemoryStats stats;
    std::vector<ProcessInfo> processes;
    std::vector<HistoryItem> history;
    OptimizeResult lastResult;
    bool hasLastResult = false;
    long long lastResultTime = 0;

    bool optimizing = false;
    bool optimizeDeep = false;
    bool trayAdded = false;
    bool reallyExit = false;
    bool startHidden = false;
    bool firstHideBalloonShown = false;

    int hover = 0;
    int pressed = 0;
    bool sliderDragging = false;
    bool windowDragging = false;
    POINT dragStart = {0, 0};
    RECT dragWindow = {0, 0, 0, 0};

    ULONGLONG toastUntil = 0;
    std::wstring toastText;
    std::wstring optStatus;

    ULONGLONG lastOptimizeTick = 0;
    ULONGLONG lastAutoCheck = 0;
    ULONGLONG lastProcessTick = 0;
    bool isAdmin = false;
    int lastTrayPercent = -1;

    std::thread worker;
};

extern AppState g_app;
extern float g_scale;

int S(int value);
int S(float value);
float SF(float value);

std::wstring FormatBytes(std::uint64_t bytes, bool compact = false);
std::wstring FormatTimeShort(long long timestamp);
std::wstring FormatDuration(int seconds);

// memory engine
MemoryStats ReadMemoryStats();
std::vector<ProcessInfo> ReadProcessList(std::size_t maxCount);
OptimizeResult OptimizeMemory(bool smartMode, bool purgeStandby, bool flushSystemCache,
                              int minWorkingSetMb);
bool IsAdministrator();

// settings / history
void LoadSettings(Settings& settings);
bool SaveSettings(const Settings& settings);
bool UpdateStartupRegistration(bool enabled);
void LoadHistory(std::vector<HistoryItem>& history);
void SaveHistory(const std::vector<HistoryItem>& history);

enum HitId {
    HIT_NONE = 0,
    HIT_MIN,
    HIT_CLOSE,
    HIT_GEAR,
    HIT_NAV_OVERVIEW,
    HIT_NAV_HISTORY,
    HIT_NAV_SETTINGS,
    HIT_OPTIMIZE,
    HIT_DEEP,
    HIT_AUTO_TOGGLE,
    HIT_EXIT,
    HIT_SAVE_SETTINGS,
    HIT_RESET_SETTINGS,
    HIT_THRESHOLD,
    HIT_INTERVAL_MINUS,
    HIT_INTERVAL_PLUS,
    HIT_CLEAR_HISTORY,
    HIT_SET_AUTO,
    HIT_SET_SMART,
    HIT_SET_PURGE,
    HIT_SET_STARTUP,
    HIT_SET_STARTMIN,
    HIT_SET_CLOSETRAY,
};

constexpr UINT WM_APP_TRAY = WM_APP + 1;
constexpr UINT WM_APP_OPTIMIZE_DONE = WM_APP + 2;
constexpr UINT WM_APP_SHOW = WM_APP + 3;

// ui
void UI_Init();
void UI_Paint(HWND hwnd, HDC hdc);
int UI_HitTest(int x, int y);
void UI_MouseMove(HWND hwnd, int x, int y);
void UI_MouseDown(HWND hwnd, int x, int y);
void UI_MouseUp(HWND hwnd, int x, int y);
void UI_Timer(HWND hwnd);
void UI_StartOptimize(bool deep, bool automatic);
void UI_OptimizeDone(bool automatic, OptimizeResult* result);
void UI_SetView(View view);
void UI_ShowToast(const std::wstring& text, int milliseconds = 3200);
void UI_RefreshProcesses();
void UI_OnSettingsApplied();
bool UI_HandleDoubleClick(int x, int y);

// tray
void Tray_Add(HWND hwnd);
void Tray_Remove();
void Tray_Update(bool force = false);
void Tray_ShowMenu(HWND hwnd);
void Tray_Notify(const std::wstring& title, const std::wstring& text, DWORD flags = NIIF_INFO);
void Tray_OnTaskbarCreated();

// window
void ShowMainWindow(HWND hwnd, View view);
void HideMainWindow(HWND hwnd);

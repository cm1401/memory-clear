#include "app.h"

#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <string>

using namespace Gdiplus;

AppState g_app;
float g_scale = 1.0f;

namespace {

const wchar_t* kClassName = L"QingYiMainWindow";
const wchar_t* kWindowTitle = L"清忆 · 内存优化";
constexpr UINT kTimerTick = 1;
constexpr UINT kTrayIconId = 1;

ULONG_PTR g_gdiplusToken = 0;
UINT g_taskbarCreatedMessage = 0;
HANDLE g_instanceMutex = nullptr;

float DetectScale() {
    int dpi = 96;
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32 != nullptr) {
        using GetDpiForSystemFn = UINT(WINAPI*)();
        auto getDpi = reinterpret_cast<GetDpiForSystemFn>(
            GetProcAddress(user32, "GetDpiForSystem"));
        if (getDpi != nullptr) {
            dpi = static_cast<int>(getDpi());
        }
    }
    if (dpi <= 0) {
        HDC dc = GetDC(nullptr);
        dpi = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(nullptr, dc);
    }

    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const float workWidth = static_cast<float>(std::max(1L, work.right - work.left));
    const float workHeight = static_cast<float>(std::max(1L, work.bottom - work.top));
    const float dpiScale = std::max(1.0f, dpi / 96.0f);
    const float fitWidth = workWidth / 1000.0f;
    const float fitHeight = workHeight / 680.0f;
    float scale = std::min(dpiScale, std::min(fitWidth, fitHeight));
    scale = std::max(0.85f, std::min(2.0f, scale));
    return scale;
}

void ApplyRoundedRegion(HWND hwnd, int width, int height) {
    HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, S(18), S(18));
    SetWindowRgn(hwnd, region, TRUE);
}

void PulseWindow(HWND hwnd) {
    FLASHWINFO info = {};
    info.cbSize = sizeof(info);
    info.hwnd = hwnd;
    info.dwFlags = FLASHW_TRAY;
    info.uCount = 1;
    info.dwTimeout = 180;
    FlashWindowEx(&info);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            g_app.hwnd = hwnd;
            SetTimer(hwnd, kTimerTick, 1000, nullptr);
            Tray_Add(hwnd);
            UI_RefreshProcesses();
            break;

        case WM_PAINT: {
            PAINTSTRUCT paint = {};
            HDC dc = BeginPaint(hwnd, &paint);
            UI_Paint(hwnd, dc);
            EndPaint(hwnd, &paint);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_TIMER:
            if (wParam == kTimerTick) {
                UI_Timer(hwnd);
            }
            break;

        case WM_MOUSEMOVE: {
            if (g_app.windowDragging) {
                POINT cursor = {};
                GetCursorPos(&cursor);
                const int dx = cursor.x - g_app.dragStart.x;
                const int dy = cursor.y - g_app.dragStart.y;
                SetWindowPos(hwnd, nullptr,
                             g_app.dragWindow.left + dx,
                             g_app.dragWindow.top + dy,
                             0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                return 0;
            }
            TRACKMOUSEEVENT track = {};
            track.cbSize = sizeof(track);
            track.dwFlags = TME_LEAVE;
            track.hwndTrack = hwnd;
            TrackMouseEvent(&track);
            UI_MouseMove(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            break;
        }

        case WM_MOUSELEAVE:
            g_app.hover = HIT_NONE;
            InvalidateRect(hwnd, nullptr, FALSE);
            break;

        case WM_LBUTTONDOWN: {
            const int x = GET_X_LPARAM(lParam);
            const int y = GET_Y_LPARAM(lParam);
            SetFocus(hwnd);
            if (y < S(58) && UI_HitTest(x, y) == HIT_NONE) {
                g_app.windowDragging = true;
                GetCursorPos(&g_app.dragStart);
                GetWindowRect(hwnd, &g_app.dragWindow);
                SetCapture(hwnd);
                return 0;
            }
            UI_MouseDown(hwnd, x, y);
            break;
        }

        case WM_LBUTTONUP: {
            if (g_app.windowDragging) {
                g_app.windowDragging = false;
                ReleaseCapture();
                return 0;
            }
            UI_MouseUp(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            break;
        }

        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                POINT cursor = {};
                GetCursorPos(&cursor);
                ScreenToClient(hwnd, &cursor);
                if (UI_HitTest(cursor.x, cursor.y) != HIT_NONE) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                } else {
                    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                }
                return TRUE;
            }
            break;

        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE && g_app.settings.minimizeToTray) {
                HideMainWindow(hwnd);
                return 0;
            }
            break;

        case WM_CLOSE:
            if (g_app.reallyExit) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (g_app.settings.closeToTray) {
                HideMainWindow(hwnd);
                if (!g_app.firstHideBalloonShown && g_app.settings.notifications) {
                    g_app.firstHideBalloonShown = true;
                    Tray_Notify(L"清忆仍在托盘中运行",
                                L"双击托盘图标可以重新打开。右键菜单可立即优化或退出。",
                                NIIF_INFO);
                }
                return 0;
            }
            g_app.reallyExit = true;
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, kTimerTick);
            if (g_app.worker.joinable()) {
                g_app.worker.join();
            }
            Tray_Remove();
            g_app.hwnd = nullptr;
            PostQuitMessage(0);
            return 0;

        case WM_QUERYENDSESSION:
            return TRUE;

        case WM_ENDSESSION:
            if (wParam != 0) {
                g_app.reallyExit = true;
            }
            break;

        case WM_APP_OPTIMIZE_DONE:
            UI_OptimizeDone(wParam != 0, reinterpret_cast<OptimizeResult*>(lParam));
            return 0;

        case WM_APP_SHOW:
            ShowMainWindow(hwnd, g_app.view);
            return 0;

        case WM_APP_TRAY: {
            const UINT event = LOWORD(lParam);
            if (event == WM_LBUTTONUP || event == WM_LBUTTONDBLCLK ||
                event == NIN_BALLOONUSERCLICK) {
                ShowMainWindow(hwnd, g_app.view);
            } else if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) {
                Tray_ShowMenu(hwnd);
            }
            return 0;
        }

        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            const int width = S(1000);
            const int height = S(680);
            info->ptMinTrackSize.x = width;
            info->ptMinTrackSize.y = height;
            info->ptMaxTrackSize.x = width;
            info->ptMaxTrackSize.y = height;
            return 0;
        }

        case WM_ACTIVATE:
            if (LOWORD(wParam) != WA_INACTIVE) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            break;

        default:
            if (message == g_taskbarCreatedMessage) {
                Tray_OnTaskbarCreated();
                return 0;
            }
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void CreateMainWindow(bool startHidden) {
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = WndProc;
    windowClass.hInstance = g_app.inst;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon = g_app.appIcon;
    windowClass.hIconSm = g_app.appIcon;
    windowClass.lpszClassName = kClassName;
    RegisterClassExW(&windowClass);

    const int width = S(1000);
    const int height = S(680);
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int x = work.left + ((work.right - work.left) - width) / 2;
    const int y = work.top + ((work.bottom - work.top) - height) / 2;

    HWND hwnd = CreateWindowExW(
        WS_EX_APPWINDOW, kClassName, kWindowTitle, WS_POPUP,
        x, y, width, height, nullptr, nullptr, g_app.inst, nullptr);
    if (hwnd == nullptr) {
        return;
    }
    g_app.hwnd = hwnd;
    SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g_app.appIcon));
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_app.appIcon));
    ApplyRoundedRegion(hwnd, width, height);

    ShowWindow(hwnd, startHidden ? SW_HIDE : SW_SHOWNORMAL);
    if (!startHidden) {
        UpdateWindow(hwnd);
        SetForegroundWindow(hwnd);
    }
}

}  // namespace

void ShowMainWindow(HWND hwnd, View view) {
    if (hwnd == nullptr) {
        return;
    }
    UI_SetView(view);
    ShowWindow(hwnd, SW_SHOW);
    ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
    PulseWindow(hwnd);
    UI_RefreshProcesses();
    InvalidateRect(hwnd, nullptr, FALSE);
}

void HideMainWindow(HWND hwnd) {
    if (hwnd != nullptr) {
        ShowWindow(hwnd, SW_HIDE);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
    g_instanceMutex = CreateMutexW(nullptr, TRUE, L"Local\\QingYiMemClean_v1");
    if (g_instanceMutex != nullptr && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(kClassName, nullptr);
        if (existing != nullptr) {
            ShowWindow(existing, SW_SHOW);
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
            PostMessageW(existing, WM_APP_SHOW, 0, 0);
        } else {
            MessageBoxW(nullptr, L"清忆已经在运行了，请查看系统托盘。", L"清忆",
                        MB_OK | MB_ICONINFORMATION);
        }
        CloseHandle(g_instanceMutex);
        return 0;
    }

    SetProcessDPIAware();
    g_scale = DetectScale();

    GdiplusStartupInput gdiplusInput;
    if (GdiplusStartup(&g_gdiplusToken, &gdiplusInput, nullptr) != Ok) {
        MessageBoxW(nullptr, L"无法初始化图形界面。", L"清忆", MB_OK | MB_ICONERROR);
        return 1;
    }

    INITCOMMONCONTROLSEX controls = {};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);

    g_taskbarCreatedMessage = RegisterWindowMessageW(L"TaskbarCreated");
    g_app.inst = instance;
    g_app.appIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    LoadSettings(g_app.settings);
    g_app.edit = g_app.settings;
    LoadHistory(g_app.history);
    g_app.lastOptimizeTick = GetTickCount64();
    g_app.startHidden = g_app.settings.startMinimized ||
                        (commandLine != nullptr && wcsstr(commandLine, L"--tray") != nullptr);

    // Refresh the startup path if the exe was moved.
    if (g_app.settings.startWithWindows) {
        UpdateStartupRegistration(true);
    }

    UI_Init();
    CreateMainWindow(g_app.startHidden);
    if (g_app.hwnd == nullptr) {
        MessageBoxW(nullptr, L"无法创建清忆窗口。", L"清忆", MB_OK | MB_ICONERROR);
        GdiplusShutdown(g_gdiplusToken);
        return 1;
    }

    MSG message = {};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    Tray_Remove();
    GdiplusShutdown(g_gdiplusToken);
    if (g_instanceMutex != nullptr) {
        ReleaseMutex(g_instanceMutex);
        CloseHandle(g_instanceMutex);
    }
    return static_cast<int>(message.wParam);
}

#include "app.h"

#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <string>

using namespace Gdiplus;

namespace {

constexpr UINT kTrayId = 1;

constexpr UINT kMenuOptimize = 1001;
constexpr UINT kMenuDeep = 1002;
constexpr UINT kMenuShow = 1003;
constexpr UINT kMenuAuto = 1004;
constexpr UINT kMenuStartup = 1005;
constexpr UINT kMenuSettings = 1006;
constexpr UINT kMenuHistory = 1007;
constexpr UINT kMenuExit = 1008;

NOTIFYICONDATAW MakeIconData() {
    NOTIFYICONDATAW data = {};
    data.cbSize = sizeof(data);
    data.hWnd = g_app.hwnd;
    data.uID = kTrayId;
    data.uCallbackMessage = WM_APP_TRAY;
    data.uFlags = NIF_MESSAGE;
    return data;
}

void SetTooltip(NOTIFYICONDATAW& data) {
    const int percent = g_app.stats.loadPercent;
    std::wstring tip = L"清忆 · 内存 " + std::to_wstring(percent) + L"%";
    if (g_app.stats.totalPhys > 0) {
        tip += L" · 可用 " + FormatBytes(g_app.stats.availPhys);
    }
    if (g_app.optimizing) {
        tip = L"清忆 · 正在优化…";
    }
    wcsncpy(data.szTip, tip.c_str(), 127);
    data.szTip[127] = L'\0';
}

HICON CreateTrayIcon(int percent) {
    Bitmap bitmap(32, 32, PixelFormat32bppARGB);
    Graphics graphics(&bitmap);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.Clear(Color(0, 0, 0, 0));

    // Dark rounded backing so the icon is readable on light and dark taskbars.
    SolidBrush backing(Color(255, 11, 42, 35));
    graphics.FillEllipse(&backing, 0, 0, 31, 31);

    Pen track(Color(95, 162, 137), 4.0f);
    track.SetStartCap(LineCapRound);
    track.SetEndCap(LineCapRound);
    graphics.DrawArc(&track, 4, 4, 23, 23, -90.0f, 359.0f);

    if (percent > 0) {
        Color color = Color(255, 80, 225, 168);
        if (percent >= 85) {
            color = Color(255, 240, 125, 109);
        } else if (percent >= 65) {
            color = Color(255, 245, 190, 100);
        }
        Pen progress(color, 4.0f);
        progress.SetStartCap(LineCapRound);
        progress.SetEndCap(LineCapRound);
        graphics.DrawArc(&progress, 4, 4, 23, 23, -90.0f,
                         359.0f * std::min(100, percent) / 100.0f);
    }

    SolidBrush center(Color(255, 205, 249, 230));
    graphics.FillEllipse(&center, 13, 13, 5, 5);

    HICON icon = nullptr;
    bitmap.GetHICON(&icon);
    return icon;
}

void ShowTrayMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }

    std::wstring header = L"内存 " + std::to_wstring(g_app.stats.loadPercent) + L"%   ·   可用 " +
                          FormatBytes(g_app.stats.availPhys);
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, header.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kMenuOptimize, L"立即优化");
    AppendMenuW(menu, MF_STRING, kMenuDeep, L"强效清理（管理员）");
    AppendMenuW(menu, MF_STRING, kMenuShow, L"打开主界面");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    UINT autoFlags = MF_STRING | (g_app.settings.autoEnabled ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuW(menu, autoFlags, kMenuAuto, L"自动优化");
    UINT startupFlags = MF_STRING | (g_app.settings.startWithWindows ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuW(menu, startupFlags, kMenuStartup, L"开机自动启动");
    AppendMenuW(menu, MF_STRING, kMenuHistory, L"优化记录");
    AppendMenuW(menu, MF_STRING, kMenuSettings, L"设置…");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kMenuExit, L"退出清忆");

    POINT cursor = {};
    GetCursorPos(&cursor);
    SetForegroundWindow(hwnd);
    UINT command = TrackPopupMenu(
        menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
        cursor.x, cursor.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);

    switch (command) {
        case kMenuOptimize:
            UI_StartOptimize(false, false);
            break;
        case kMenuDeep:
            UI_StartOptimize(true, false);
            break;
        case kMenuShow:
            ShowMainWindow(hwnd, g_app.view);
            break;
        case kMenuAuto:
            g_app.settings.autoEnabled = !g_app.settings.autoEnabled;
            SaveSettings(g_app.settings);
            Tray_Update(true);
            if (IsWindowVisible(hwnd)) {
                UI_ShowToast(g_app.settings.autoEnabled ? L"自动优化已开启" : L"自动优化已关闭");
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case kMenuStartup:
            g_app.settings.startWithWindows = !g_app.settings.startWithWindows;
            SaveSettings(g_app.settings);
            if (!UpdateStartupRegistration(g_app.settings.startWithWindows)) {
                Tray_Notify(L"清忆", L"开机启动设置失败，请检查权限。", NIIF_WARNING);
            } else {
                Tray_Notify(L"清忆",
                            g_app.settings.startWithWindows ? L"已设置开机自动启动"
                                                           : L"已取消开机自动启动");
            }
            Tray_Update(true);
            break;
        case kMenuHistory:
            ShowMainWindow(hwnd, View::History);
            break;
        case kMenuSettings:
            ShowMainWindow(hwnd, View::Settings);
            break;
        case kMenuExit:
            g_app.reallyExit = true;
            DestroyWindow(hwnd);
            break;
        default:
            break;
    }
}

}  // namespace

void Tray_Add(HWND hwnd) {
    if (g_app.trayAdded) {
        return;
    }
    NOTIFYICONDATAW data = MakeIconData();
    data.uFlags |= NIF_ICON | NIF_TIP;
    data.hIcon = g_app.appIcon;
    SetTooltip(data);
    if (Shell_NotifyIconW(NIM_ADD, &data)) {
        g_app.trayAdded = true;
        Tray_Update(true);
    }
}

void Tray_Remove() {
    if (!g_app.trayAdded) {
        return;
    }
    NOTIFYICONDATAW data = MakeIconData();
    Shell_NotifyIconW(NIM_DELETE, &data);
    g_app.trayAdded = false;
    if (g_app.trayIcon != nullptr) {
        DestroyIcon(g_app.trayIcon);
        g_app.trayIcon = nullptr;
    }
}

void Tray_Update(bool force) {
    if (!g_app.trayAdded || g_app.hwnd == nullptr) {
        return;
    }
    const int percent = g_app.stats.loadPercent;
    if (!force && percent == g_app.lastTrayPercent) {
        return;
    }

    HICON icon = CreateTrayIcon(percent);
    if (icon != nullptr) {
        HICON old = g_app.trayIcon;
        g_app.trayIcon = icon;
        NOTIFYICONDATAW data = MakeIconData();
        data.uFlags |= NIF_ICON;
        data.hIcon = icon;
        SetTooltip(data);
        Shell_NotifyIconW(NIM_MODIFY, &data);
        if (old != nullptr && old != g_app.appIcon) {
            DestroyIcon(old);
        }
    } else {
        NOTIFYICONDATAW data = MakeIconData();
        data.uFlags |= NIF_TIP;
        SetTooltip(data);
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }
    g_app.lastTrayPercent = percent;
}

void Tray_ShowMenu(HWND hwnd) {
    ShowTrayMenu(hwnd);
}

void Tray_Notify(const std::wstring& title, const std::wstring& text, DWORD flags) {
    if (!g_app.trayAdded) {
        return;
    }
    NOTIFYICONDATAW data = MakeIconData();
    data.uFlags |= NIF_INFO;
    wcsncpy(data.szInfoTitle, title.c_str(), 63);
    data.szInfoTitle[63] = L'\0';
    wcsncpy(data.szInfo, text.c_str(), 255);
    data.szInfo[255] = L'\0';
    data.dwInfoFlags = flags;
    data.uTimeout = 5000;
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

void Tray_OnTaskbarCreated() {
    g_app.trayAdded = false;
    if (g_app.trayIcon != nullptr) {
        DestroyIcon(g_app.trayIcon);
        g_app.trayIcon = nullptr;
    }
    Tray_Add(g_app.hwnd);
}

#include "app.h"

#include <cmath>
#include <ctime>
#include <iomanip>
#include <sstream>

int S(int value) {
    return static_cast<int>(std::lround(value * g_scale));
}

int S(float value) {
    return static_cast<int>(std::lround(value * g_scale));
}

float SF(float value) {
    return value * g_scale;
}

std::wstring FormatBytes(std::uint64_t bytes, bool compact) {
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    const double tb = gb * 1024.0;

    std::wostringstream out;
    out.setf(std::ios::fixed);
    if (bytes >= static_cast<std::uint64_t>(tb)) {
        out << std::setprecision(2) << (bytes / tb) << (compact ? L"T" : L" TB");
    } else if (bytes >= static_cast<std::uint64_t>(gb)) {
        out << std::setprecision(2) << (bytes / gb) << (compact ? L"G" : L" GB");
    } else if (bytes >= static_cast<std::uint64_t>(mb)) {
        out << std::setprecision(1) << (bytes / mb) << (compact ? L"M" : L" MB");
    } else if (bytes >= static_cast<std::uint64_t>(kb)) {
        out << std::setprecision(0) << (bytes / kb) << (compact ? L"K" : L" KB");
    } else {
        out << bytes << (compact ? L"B" : L" B");
    }
    return out.str();
}

std::wstring FormatTimeShort(long long timestamp) {
    std::time_t value = static_cast<std::time_t>(timestamp);
    std::tm tmValue = {};
    localtime_s(&tmValue, &value);
    wchar_t buffer[64] = {};
    swprintf(buffer, 64, L"%02d-%02d %02d:%02d",
             tmValue.tm_mon + 1, tmValue.tm_mday,
             tmValue.tm_hour, tmValue.tm_min);
    return buffer;
}

std::wstring FormatDuration(int seconds) {
    if (seconds <= 0) {
        return L"<1 秒";
    }
    if (seconds < 60) {
        return std::to_wstring(seconds) + L" 秒";
    }
    return std::to_wstring(seconds / 60) + L" 分 " +
           std::to_wstring(seconds % 60) + L" 秒";
}

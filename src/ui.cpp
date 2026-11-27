#include "app.h"

#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <cwchar>
#include <string>
#include <vector>

using namespace Gdiplus;

namespace {

const Color kBg(243, 247, 245);
const Color kCard(255, 255, 255);
const Color kInk(20, 37, 31);
const Color kMuted(110, 130, 121);
const Color kFaint(154, 171, 163);
const Color kLine(227, 236, 231);
const Color kMint(20, 163, 122);
const Color kMintDark(11, 123, 91);
const Color kMintPale(232, 247, 241);
const Color kAmber(230, 162, 60);
const Color kAmberPale(253, 246, 232);
const Color kRed(217, 83, 79);
const Color kRedPale(252, 237, 235);
const Color kSidebar(11, 42, 35);
const Color kSidebar2(15, 58, 48);

Font* fLogo = nullptr;
Font* fBrandSub = nullptr;
Font* fH1 = nullptr;
Font* fSub = nullptr;
Font* fCardTitle = nullptr;
Font* fCardSub = nullptr;
Font* fBody = nullptr;
Font* fSmall = nullptr;
Font* fTiny = nullptr;
Font* fRing = nullptr;
Font* fRingLabel = nullptr;
Font* fStat = nullptr;
Font* fStatLabel = nullptr;
Font* fButton = nullptr;
Font* fNav = nullptr;
Font* fToast = nullptr;
Font* fBig = nullptr;
Font* fHistory = nullptr;

Font* MakeFont(float size, int style) {
    static FontFamily* family = nullptr;
    if (family == nullptr) {
        family = new FontFamily(L"Microsoft YaHei UI");
        if (family->GetLastStatus() != Ok) {
            delete family;
            family = new FontFamily(L"Segoe UI");
        }
    }
    return new Font(family, size * g_scale, style, UnitPixel);
}

void InitFonts() {
    if (fLogo != nullptr) {
        return;
    }
    fLogo = MakeFont(19, FontStyleBold);
    fBrandSub = MakeFont(8, FontStyleRegular);
    fH1 = MakeFont(21, FontStyleBold);
    fSub = MakeFont(9.5f, FontStyleRegular);
    fCardTitle = MakeFont(13, FontStyleBold);
    fCardSub = MakeFont(8, FontStyleRegular);
    fBody = MakeFont(10.5f, FontStyleRegular);
    fSmall = MakeFont(9, FontStyleRegular);
    fTiny = MakeFont(7.5f, FontStyleRegular);
    fRing = MakeFont(38, FontStyleBold);
    fRingLabel = MakeFont(8.5f, FontStyleRegular);
    fStat = MakeFont(18, FontStyleBold);
    fStatLabel = MakeFont(8, FontStyleRegular);
    fButton = MakeFont(10.5f, FontStyleBold);
    fNav = MakeFont(9.5f, FontStyleRegular);
    fToast = MakeFont(9.5f, FontStyleRegular);
    fBig = MakeFont(31, FontStyleBold);
    fHistory = MakeFont(9, FontStyleRegular);
}

RectF R(float x, float y, float w, float h) {
    return RectF(x * g_scale, y * g_scale, w * g_scale, h * g_scale);
}

bool InRect(float px, float py, float x, float y, float w, float h) {
    return px >= x && py >= y && px <= x + w && py <= y + h;
}

void AddRoundedPath(GraphicsPath& path, const RectF& rect, float radius) {
    const float maxRadius = std::min(rect.Width, rect.Height) * 0.5f;
    radius = std::min(radius * g_scale, maxRadius);
    const float d = radius * 2.0f;
    if (radius <= 0.5f) {
        path.AddRectangle(rect);
        return;
    }
    path.AddArc(rect.X, rect.Y, d, d, 180.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - d, rect.Y, d, d, 270.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - d, rect.Y + rect.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(rect.X, rect.Y + rect.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void FillRounded(Graphics& g, const RectF& rect, float radius, const Color& color) {
    GraphicsPath path;
    AddRoundedPath(path, rect, radius);
    SolidBrush brush(color);
    g.FillPath(&brush, &path);
}

void StrokeRounded(Graphics& g, const RectF& rect, float radius, const Color& color,
                   float width = 1.0f) {
    GraphicsPath path;
    AddRoundedPath(path, rect, radius);
    Pen pen(color, width * g_scale);
    g.DrawPath(&pen, &path);
}

void DrawCard(Graphics& g, const RectF& rect) {
    RectF shadow = rect;
    shadow.Offset(0.0f, 3.0f * g_scale);
    FillRounded(g, shadow, 16, Color(14, 20, 40, 32));
    FillRounded(g, rect, 16, kCard);
    StrokeRounded(g, rect, 16, kLine, 1.0f);
}

void Text(Graphics& g, const std::wstring& value, Font* font, const Color& color,
          const RectF& rect, StringAlignment align = StringAlignmentNear,
          StringAlignment valign = StringAlignmentCenter, bool wrap = false,
          bool ellipsis = true) {
    if (value.empty()) {
        return;
    }
    StringFormat format;
    format.SetAlignment(align);
    format.SetLineAlignment(valign);
    format.SetTrimming(ellipsis ? StringTrimmingEllipsisCharacter : StringTrimmingNone);
    if (!wrap) {
        format.SetFormatFlags(StringFormatFlagsNoWrap);
    }
    SolidBrush brush(color);
    g.DrawString(value.c_str(), static_cast<INT>(value.size()), font, rect, &format, &brush);
}

float MeasureWidth(Graphics& g, const std::wstring& value, Font* font) {
    if (value.empty()) {
        return 0.0f;
    }
    StringFormat format;
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    RectF bounds;
    g.MeasureString(value.c_str(), static_cast<INT>(value.size()), font, PointF(0, 0),
                    &format, &bounds);
    return bounds.Width;
}

void Pill(Graphics& g, const RectF& rect, const Color& fill, const Color& textColor,
          const std::wstring& value, Font* font) {
    FillRounded(g, rect, rect.Height * 0.5f, fill);
    Text(g, value, font, textColor, rect, StringAlignmentCenter, StringAlignmentCenter);
}

void DrawButton(Graphics& g, const RectF& rect, const std::wstring& label, Font* font,
                bool primary, bool hover, bool pressed, bool disabled) {
    if (!primary) {
        Color fill = hover ? Color(242, 249, 245) : kCard;
        if (pressed) {
            fill = Color(235, 245, 240);
        }
        FillRounded(g, rect, 11, fill);
        StrokeRounded(g, rect, 11, hover ? Color(190, 218, 205) : Color(214, 228, 220), 1.0f);
        Text(g, label, font, disabled ? kFaint : kMuted, rect,
             StringAlignmentCenter, StringAlignmentCenter);
        return;
    }

    if (disabled) {
        FillRounded(g, rect, 11, Color(226, 235, 230));
        Text(g, label, font, Color(150, 165, 157), rect,
             StringAlignmentCenter, StringAlignmentCenter);
        return;
    }

    RectF shadow = rect;
    shadow.Offset(0, 3.0f * g_scale);
    FillRounded(g, shadow, 11, Color(34, 9, 86, 63));
    Color a = pressed ? Color(9, 105, 78) : (hover ? Color(25, 184, 137) : Color(20, 169, 124));
    Color b = pressed ? Color(7, 92, 68) : (hover ? Color(12, 137, 103) : Color(10, 119, 89));
    LinearGradientBrush brush(rect, a, b, LinearGradientModeForwardDiagonal);
    GraphicsPath path;
    AddRoundedPath(path, rect, 11);
    g.FillPath(&brush, &path);
    Text(g, label, font, Color(255, 255, 255), rect,
         StringAlignmentCenter, StringAlignmentCenter);
}

void DrawToggle(Graphics& g, const RectF& rect, bool on, bool hover) {
    Color track = on ? kMint : Color(206, 220, 213);
    if (hover) {
        track = on ? Color(23, 181, 135) : Color(194, 212, 204);
    }
    FillRounded(g, rect, rect.Height * 0.5f, track);
    const float knob = rect.Height - 4.0f * g_scale;
    const float x = on ? rect.X + rect.Width - knob - 2.0f * g_scale
                       : rect.X + 2.0f * g_scale;
    const float y = rect.Y + 2.0f * g_scale;
    SolidBrush shadow(Color(30, 20, 35, 28));
    g.FillEllipse(&shadow, x, y + 1.0f * g_scale, knob, knob);
    SolidBrush white(Color(255, 255, 255));
    g.FillEllipse(&white, x, y, knob, knob);
}

void DrawClose(Graphics& g, const RectF& rect, bool hover) {
    if (hover) {
        FillRounded(g, rect, 8, Color(252, 235, 233));
    }
    Pen pen(hover ? kRed : kMuted, 1.5f * g_scale);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    const float pad = 8.0f * g_scale;
    g.DrawLine(&pen, rect.X + pad, rect.Y + pad, rect.X + rect.Width - pad, rect.Y + rect.Height - pad);
    g.DrawLine(&pen, rect.X + rect.Width - pad, rect.Y + pad, rect.X + pad, rect.Y + rect.Height - pad);
}

void DrawMinimize(Graphics& g, const RectF& rect, bool hover) {
    if (hover) {
        FillRounded(g, rect, 8, Color(238, 247, 242));
    }
    Pen pen(hover ? kInk : kMuted, 1.5f * g_scale);
    g.DrawLine(&pen, rect.X + 8.0f * g_scale, rect.Y + rect.Height * 0.55f,
               rect.X + rect.Width - 8.0f * g_scale, rect.Y + rect.Height * 0.55f);
}

void DrawGear(Graphics& g, const RectF& rect, bool active, bool hover) {
    if (active || hover) {
        FillRounded(g, rect, 9, active ? kMintPale : Color(242, 249, 245));
    }
    const Color color = active ? kMintDark : kMuted;
    Pen pen(color, 1.5f * g_scale);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    const float x1 = rect.X + 9.0f * g_scale;
    const float x2 = rect.X + rect.Width - 9.0f * g_scale;
    const float rows[3] = {rect.Y + 10.0f * g_scale, rect.Y + 15.0f * g_scale,
                           rect.Y + 20.0f * g_scale};
    const float knobs[3] = {0.35f, 0.68f, 0.48f};
    for (int i = 0; i < 3; i++) {
        g.DrawLine(&pen, x1, rows[i], x2, rows[i]);
        const float kx = x1 + (x2 - x1) * knobs[i];
        SolidBrush brush(color);
        g.FillEllipse(&brush, kx - 2.4f * g_scale, rows[i] - 2.4f * g_scale,
                      4.8f * g_scale, 4.8f * g_scale);
    }
}

void DrawNavIcon(Graphics& g, const RectF& rect, int type, const Color& color) {
    Pen pen(color, 1.5f * g_scale);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    if (type == 0) {
        for (int row = 0; row < 2; row++) {
            for (int col = 0; col < 2; col++) {
                RectF cell(rect.X + col * 8.0f * g_scale, rect.Y + row * 8.0f * g_scale,
                           5.0f * g_scale, 5.0f * g_scale);
                FillRounded(g, cell, 1.5f, color);
            }
        }
    } else if (type == 1) {
        for (int i = 0; i < 3; i++) {
            const float y = rect.Y + (4.0f + i * 5.0f) * g_scale;
            g.DrawLine(&pen, rect.X, y, rect.X + rect.Width, y);
            SolidBrush brush(color);
            g.FillEllipse(&brush, rect.X + (i == 1 ? 3.0f : 8.0f) * g_scale,
                          y - 2.0f * g_scale, 4.0f * g_scale, 4.0f * g_scale);
        }
    } else {
        for (int i = 0; i < 3; i++) {
            const float y = rect.Y + (4.0f + i * 5.0f) * g_scale;
            g.DrawLine(&pen, rect.X, y, rect.X + rect.Width, y);
            const float kx = rect.X + (i == 0 ? 5.0f : i == 1 ? 11.0f : 7.0f) * g_scale;
            SolidBrush brush(color);
            g.FillEllipse(&brush, kx, y - 2.0f * g_scale, 4.0f * g_scale, 4.0f * g_scale);
        }
    }
}

void DrawLogo(Graphics& g) {
    const RectF box = R(22, 22, 42, 42);
    RectF shadow = box;
    shadow.Offset(0, 2.0f * g_scale);
    FillRounded(g, shadow, 12, Color(70, 4, 25, 18));
    LinearGradientBrush brush(box, Color(35, 205, 155), Color(10, 122, 91),
                              LinearGradientModeForwardDiagonal);
    GraphicsPath path;
    AddRoundedPath(path, box, 12);
    g.FillPath(&brush, &path);
    Pen ring(Color(213, 255, 238), 3.0f * g_scale);
    ring.SetStartCap(LineCapRound);
    ring.SetEndCap(LineCapRound);
    RectF ringBox(box.X + 10.0f * g_scale, box.Y + 8.0f * g_scale,
                  22.0f * g_scale, 25.0f * g_scale);
    g.DrawArc(&ring, ringBox, -90.0f, 270.0f);
    SolidBrush dot(Color(255, 255, 255));
    g.FillEllipse(&dot, box.X + 19.0f * g_scale, box.Y + 18.0f * g_scale,
                  5.0f * g_scale, 5.0f * g_scale);
}

void DrawNav(Graphics& g, const wchar_t* label, int iconType, int hitId, bool active,
             float y) {
    const RectF row = R(14, y, 182, 38);
    if (active || g_app.hover == hitId) {
        FillRounded(g, row, 10, active ? Color(22, 255, 255, 255) : Color(10, 255, 255, 255));
    }
    if (active) {
        FillRounded(g, R(14, y + 10, 3, 18), 2, kMint);
    }
    DrawNavIcon(g, R(30, y + 12, 14, 14), iconType,
                active ? Color(160, 245, 213) : Color(157, 180, 170));
    Text(g, label, fNav, active ? Color(235, 255, 247) : Color(170, 194, 183),
         R(56, y, 128, 38), StringAlignmentNear, StringAlignmentCenter);
}

void DrawSidebar(Graphics& g) {
    RectF sidebar(0, 0, S(210), S(680));
    LinearGradientBrush brush(sidebar, kSidebar, kSidebar2, LinearGradientModeVertical);
    g.FillRectangle(&brush, sidebar);

    Pen ring(Color(22, 119, 220, 184), 1.0f);
    g.DrawEllipse(&ring, S(105), S(545), S(210), S(210));
    g.DrawEllipse(&ring, S(145), S(585), S(210), S(210));

    DrawLogo(g);
    Text(g, L"清忆", fLogo, Color(240, 255, 249), R(76, 25, 100, 25));
    Text(g, L"MEMCLEAN", fBrandSub, Color(124, 209, 173), R(77, 48, 110, 12));

    Text(g, L"当前内存", fStatLabel, Color(145, 176, 163), R(22, 100, 166, 14));
    const std::wstring percent = std::to_wstring(g_app.stats.loadPercent) + L"%";
    Text(g, percent, fBig, Color(240, 255, 249), R(22, 114, 166, 42));
    Text(g, FormatBytes(g_app.stats.usedPhys) + L" / " + FormatBytes(g_app.stats.totalPhys),
         fSmall, Color(154, 184, 171), R(22, 156, 168, 16));

    FillRounded(g, R(22, 180, 166, 5), 2.5f, Color(25, 255, 255, 255));
    if (g_app.stats.totalPhys > 0) {
        const float width = 166.0f * std::min(1.0f, g_app.stats.loadPercent / 100.0f);
        FillRounded(g, R(22, 180, width, 5), 2.5f, kMint);
    }

    DrawNav(g, L"概览", 0, HIT_NAV_OVERVIEW, g_app.view == View::Overview, 222);
    DrawNav(g, L"优化记录", 1, HIT_NAV_HISTORY, g_app.view == View::History, 266);
    DrawNav(g, L"设置", 2, HIT_NAV_SETTINGS, g_app.view == View::Settings, 310);

    FillRounded(g, R(14, 540, 182, 76), 12, Color(8, 255, 255, 255));
    StrokeRounded(g, R(14, 540, 182, 76), 12, Color(12, 255, 255, 255), 1.0f);
    SolidBrush dot(Color(105, 233, 182));
    g.FillEllipse(&dot, S(26), S(554), S(7), S(7));
    Text(g, L"托盘常驻", fSmall, Color(228, 250, 240), R(40, 548, 140, 18));
    Text(g, L"关闭窗口后继续优化", fTiny, Color(141, 171, 158), R(26, 568, 150, 14));
    Text(g, g_app.settings.autoEnabled ? L"自动优化已开启" : L"自动优化已关闭",
         fTiny, g_app.settings.autoEnabled ? Color(128, 228, 191) : Color(157, 174, 166),
         R(26, 588, 150, 14));

    const RectF exitRect = R(22, 632, 160, 24);
    if (g_app.hover == HIT_EXIT) {
        FillRounded(g, exitRect, 7, Color(8, 255, 255, 255));
    }
    Text(g, L"退出清忆", fTiny, Color(150, 177, 164), exitRect);
}

void DrawHeader(Graphics& g) {
    const wchar_t* title = L"内存概览";
    const wchar_t* subtitle = L"把闲置内存，还给正在用的程序";
    if (g_app.view == View::Settings) {
        title = L"设置";
        subtitle = L"调整自动优化、托盘和启动行为";
    } else if (g_app.view == View::History) {
        title = L"优化记录";
        subtitle = L"每次清理的真实可用内存变化";
    }
    Text(g, title, fH1, kInk, R(232, 22, 500, 30));
    Text(g, subtitle, fSub, kMuted, R(232, 53, 520, 18));

    if (g_app.view == View::Overview) {
        const bool on = g_app.settings.autoEnabled;
        Pill(g, R(700, 23, 148, 28), on ? kMintPale : Color(238, 244, 241),
             on ? kMintDark : kMuted,
             on ? L"自动优化 · 已开启" : L"自动优化 · 已关闭", fTiny);
    }

    const bool gearHover = g_app.hover == HIT_GEAR;
    DrawGear(g, R(872, 21, 30, 30), g_app.view == View::Settings, gearHover);
    DrawMinimize(g, R(914, 21, 28, 28), g_app.hover == HIT_MIN);
    DrawClose(g, R(950, 21, 28, 28), g_app.hover == HIT_CLOSE);
}

void DrawRing(Graphics& g, const RectF& rect, int percent) {
    const float width = 14.0f * g_scale;
    RectF ring = rect;
    ring.Inflate(-width * 0.5f, -width * 0.5f);

    Pen track(Color(231, 241, 236), width);
    track.SetStartCap(LineCapRound);
    track.SetEndCap(LineCapRound);
    g.DrawArc(&track, ring, -90.0f, 359.9f);

    if (percent > 0) {
        Color a = kMint;
        Color b = Color(91, 222, 172);
        if (percent >= 85) {
            a = kRed;
            b = Color(240, 137, 121);
        } else if (percent >= 65) {
            a = kAmber;
            b = Color(245, 190, 100);
        }
        LinearGradientBrush gradient(ring, a, b, LinearGradientModeForwardDiagonal);
        Pen progress(&gradient, width);
        progress.SetStartCap(LineCapRound);
        progress.SetEndCap(LineCapRound);
        g.DrawArc(&progress, ring, -90.0f, 359.9f * std::min(100, percent) / 100.0f);
    }

    Pen inner(Color(241, 247, 244), 1.0f);
    RectF innerRect = ring;
    innerRect.Inflate(-width * 0.9f, -width * 0.9f);
    g.DrawEllipse(&inner, innerRect);

    const std::wstring value = std::to_wstring(percent) + L"%";
    Text(g, value, fRing, kInk, RectF(rect.X, rect.Y + 54.0f * g_scale,
                                      rect.Width, 52.0f * g_scale),
         StringAlignmentCenter, StringAlignmentCenter);
    Text(g, L"已用物理内存", fRingLabel, kMuted,
         RectF(rect.X, rect.Y + 108.0f * g_scale, rect.Width, 18.0f * g_scale),
         StringAlignmentCenter, StringAlignmentCenter);
    Text(g, FormatBytes(g_app.stats.usedPhys) + L" / " + FormatBytes(g_app.stats.totalPhys),
         fSmall, kInk, RectF(rect.X, rect.Y + 128.0f * g_scale, rect.Width, 18.0f * g_scale),
         StringAlignmentCenter, StringAlignmentCenter);
}

void StatRow(Graphics& g, float x, float y, const wchar_t* label, const std::wstring& value,
             const Color& dotColor, Font* valueFont = nullptr) {
    SolidBrush dot(dotColor);
    g.FillEllipse(&dot, S(x), S(y + 5), S(6), S(6));
    Text(g, label, fStatLabel, kMuted, R(x + 13, y, 100, 16));
    Text(g, value, valueFont != nullptr ? valueFont : fStat, kInk,
         R(x + 13, y + 17, 190, 28));
}

void DrawMemoryCard(Graphics& g) {
    DrawCard(g, R(232, 84, 500, 292));
    Text(g, L"物理内存", fCardTitle, kInk, R(256, 102, 180, 22));
    Text(g, L"实时", fCardSub, kFaint, R(682, 106, 28, 16), StringAlignmentFar);
    DrawRing(g, R(256, 132, 206, 206), g_app.stats.loadPercent);

    StatRow(g, 500, 124, L"可用内存", FormatBytes(g_app.stats.availPhys), kMint);
    StatRow(g, 500, 190, L"系统缓存", FormatBytes(g_app.stats.systemCache), Color(113, 147, 203));
    StatRow(g, 500, 256, L"已提交",
            FormatBytes(g_app.stats.commitTotal) + L" / " + FormatBytes(g_app.stats.commitLimit),
            kAmber, fBody);

    const std::wstring meta = L"进程 " + std::to_wstring(g_app.stats.processCount) +
                              L"   ·   线程 " + std::to_wstring(g_app.stats.threadCount);
    Text(g, meta, fTiny, kFaint, R(500, 326, 210, 16));
}

void DrawActionCard(Graphics& g) {
    DrawCard(g, R(746, 84, 232, 292));
    Text(g, L"一键优化", fCardTitle, kInk, R(764, 102, 180, 22));
    Text(g, L"为大型程序腾出空间", fCardSub, kMuted, R(764, 123, 196, 16));

    const bool busy = g_app.optimizing;
    DrawButton(g, R(764, 150, 196, 44), busy ? L"正在优化…" : L"立即优化", fButton,
               true, g_app.hover == HIT_OPTIMIZE, g_app.pressed == HIT_OPTIMIZE, busy);
    DrawButton(g, R(764, 202, 196, 38), L"强效清理", fButton, false,
               g_app.hover == HIT_DEEP, g_app.pressed == HIT_DEEP, busy);
    Text(g, g_app.isAdmin ? L"强效清理会包含前台程序" : L"强效清理需要管理员权限",
         fTiny, kAmber, R(764, 243, 196, 14));

    Pen divider(kLine, 1.0f);
    g.DrawLine(&divider, S(764), S(266), S(960), S(266));

    const bool autoOn = g_app.settings.autoEnabled;
    Text(g, L"自动优化", fSmall, kInk, R(764, 276, 120, 18));
    Text(g, L"≥" + std::to_wstring(g_app.settings.threshold) + L"% · 每" +
              std::to_wstring(g_app.settings.intervalMinutes) + L"分钟",
         fTiny, kMuted, R(764, 293, 150, 14));
    DrawToggle(g, R(906, 274, 38, 22), autoOn, g_app.hover == HIT_AUTO_TOGGLE);

    if (g_app.hasLastResult) {
        Text(g, L"上次 +" + FormatBytes(g_app.lastResult.freedBytes), fSmall, kMintDark,
             R(764, 324, 180, 18));
        Text(g, FormatTimeShort(g_app.lastResultTime), fTiny, kFaint,
             R(764, 342, 180, 12));
    } else {
        Text(g, L"还没有优化记录", fTiny, kFaint, R(764, 324, 180, 16));
    }
}

const wchar_t* ProcessTag(const ProcessInfo& process) {
    if (process.current) {
        return L"本程序";
    }
    if (process.critical) {
        return L"系统";
    }
    if (process.foreground) {
        return L"前台";
    }
    if (process.visible) {
        return L"窗口";
    }
    return L"后台";
}

Color ProcessTagColor(const ProcessInfo& process, Color& fill) {
    if (process.current) {
        fill = kMintPale;
        return kMintDark;
    }
    if (process.critical) {
        fill = kRedPale;
        return kRed;
    }
    if (process.foreground) {
        fill = kAmberPale;
        return kAmber;
    }
    if (process.visible) {
        fill = Color(236, 243, 250);
        return Color(75, 116, 174);
    }
    fill = Color(242, 246, 244);
    return kMuted;
}

void DrawProcessCard(Graphics& g) {
    DrawCard(g, R(232, 392, 746, 266));
    Text(g, L"内存占用", fCardTitle, kInk, R(250, 408, 180, 22));
    Text(g, L"TOP 5 · 智能模式只跳过当前前台程序", fCardSub, kMuted, R(250, 428, 400, 16));
    Text(g, L"每 3 秒刷新", fTiny, kFaint, R(840, 412, 118, 14), StringAlignmentFar);

    Text(g, L"进程", fTiny, kFaint, R(250, 452, 300, 14));
    Text(g, L"类型", fTiny, kFaint, R(680, 452, 70, 14));
    Text(g, L"工作集", fTiny, kFaint, R(820, 452, 138, 14), StringAlignmentFar);
    Pen divider(kLine, 1.0f);
    g.DrawLine(&divider, S(250), S(472), S(960), S(472));

    if (g_app.processes.empty()) {
        Text(g, L"正在读取进程信息…", fSmall, kFaint, R(250, 500, 500, 22));
        return;
    }

    const int count = std::min<int>(5, static_cast<int>(g_app.processes.size()));
    for (int i = 0; i < count; i++) {
        const ProcessInfo& process = g_app.processes[i];
        const float y = 484.0f + i * 35.0f;
        const float iconX = 250.0f;
        const float iconY = y - 11.0f;

        Color iconBg = Color(232, 247, 241);
        if (i == 1) iconBg = Color(238, 241, 252);
        if (i == 2) iconBg = Color(253, 246, 232);
        if (i == 3) iconBg = Color(240, 246, 243);
        FillRounded(g, R(iconX, iconY, 24, 24), 7, iconBg);
        std::wstring initial = process.name.empty() ? L"?" : process.name.substr(0, 1);
        CharUpperBuffW(&initial[0], 1);
        Text(g, initial, fTiny, kInk, R(iconX, iconY, 24, 24),
             StringAlignmentCenter, StringAlignmentCenter);

        Text(g, process.name, fBody, kInk, R(284, y - 12, 360, 20));
        Text(g, L"PID " + std::to_wstring(process.pid), fTiny, kFaint,
             R(284, y + 5, 200, 12));

        Color tagFill = kMintPale;
        Color tagText = ProcessTagColor(process, tagFill);
        const std::wstring tag = ProcessTag(process);
        Pill(g, R(680, y - 8, 48, 19), tagFill, tagText, tag, fTiny);

        Text(g, FormatBytes(process.workingSet), fBody, kInk,
             R(820, y - 11, 138, 22), StringAlignmentFar);
        if (i < count - 1) {
            Pen rowLine(Color(242, 246, 244), 1.0f);
            g.DrawLine(&rowLine, S(250), S(y + 20), S(960), S(y + 20));
        }
    }
}

void DrawOverview(Graphics& g) {
    DrawMemoryCard(g);
    DrawActionCard(g);
    DrawProcessCard(g);
}

void SettingRow(Graphics& g, float x, float y, float width, const wchar_t* label,
                const wchar_t* description, bool value, int hitId) {
    Text(g, label, fBody, kInk, R(x, y, width - 80, 20));
    if (description != nullptr && description[0] != 0) {
        Text(g, description, fTiny, kMuted, R(x, y + 19, width - 80, 14));
    }
    DrawToggle(g, R(x + width - 40, y + 3, 38, 22), value, g_app.hover == hitId);
}

void DrawSettings(Graphics& g) {
    DrawCard(g, R(232, 84, 746, 196));
    Text(g, L"自动优化", fCardTitle, kInk, R(256, 102, 400, 22));
    Text(g, L"内存达到阈值时，在后台安静地整理", fCardSub, kMuted, R(256, 122, 500, 16));

    SettingRow(g, 256, 142, 690, L"启用自动优化", L"关闭后只能手动点击「立即优化」",
               g_app.edit.autoEnabled, HIT_SET_AUTO);

    Text(g, L"触发阈值", fSmall, kMuted, R(256, 182, 100, 18));
    const RectF slider = R(390, 188, 300, 14);
    FillRounded(g, slider, 7, Color(232, 241, 236));
    const float ratio = (g_app.edit.threshold - 50) / 45.0f;
    FillRounded(g, R(390, 188, 300.0f * ratio, 14), 7, kMint);
    const float knobX = 390.0f + 300.0f * ratio;
    SolidBrush knob(Color(255, 255, 255));
    g.FillEllipse(&knob, S(knobX - 7), S(184), S(14), S(14));
    Pen knobBorder(Color(211, 231, 220), 1.0f);
    g.DrawEllipse(&knobBorder, S(knobX - 7), S(184), S(14), S(14));
    Text(g, std::to_wstring(g_app.edit.threshold) + L"%", fBody, kInk,
         R(704, 182, 80, 20));

    Text(g, L"检查间隔", fSmall, kMuted, R(256, 218, 100, 18));
    DrawButton(g, R(390, 214, 28, 24), L"−", fSmall, false,
               g_app.hover == HIT_INTERVAL_MINUS, g_app.pressed == HIT_INTERVAL_MINUS, false);
    Text(g, std::to_wstring(g_app.edit.intervalMinutes) + L" 分钟", fBody, kInk,
         R(426, 214, 100, 24));
    DrawButton(g, R(502, 214, 28, 24), L"+", fSmall, false,
               g_app.hover == HIT_INTERVAL_PLUS, g_app.pressed == HIT_INTERVAL_PLUS, false);
    Text(g, L"内存高时自动整理的最小间隔", fTiny, kFaint, R(552, 216, 240, 18));

    DrawCard(g, R(232, 294, 746, 174));
    Text(g, L"托盘与启动", fCardTitle, kInk, R(256, 312, 400, 22));
    SettingRow(g, 256, 348, 690, L"开机自动启动", L"登录 Windows 后自动驻留托盘",
               g_app.edit.startWithWindows, HIT_SET_STARTUP);
    SettingRow(g, 256, 388, 690, L"启动时最小化到托盘", L"不打开主窗口，直接开始监控内存",
               g_app.edit.startMinimized, HIT_SET_STARTMIN);
    SettingRow(g, 256, 428, 690, L"关闭窗口时最小化到托盘", L"关闭窗口不退出，方便持续优化",
               g_app.edit.closeToTray, HIT_SET_CLOSETRAY);

    DrawCard(g, R(232, 482, 746, 112));
    Text(g, L"优化范围", fCardTitle, kInk, R(256, 498, 400, 22));
    SettingRow(g, 256, 528, 690, L"智能模式", L"跳过当前前台程序，后台窗口仍会整理",
               g_app.edit.smartMode, HIT_SET_SMART);
    SettingRow(g, 256, 562, 690, L"自动优化时清理待机列表", L"需要管理员权限；减少缓存，不建议频繁使用",
               g_app.edit.autoPurgeStandby, HIT_SET_PURGE);

    DrawButton(g, R(704, 614, 114, 38), L"恢复默认", fButton, false,
               g_app.hover == HIT_RESET_SETTINGS, g_app.pressed == HIT_RESET_SETTINGS, false);
    DrawButton(g, R(832, 614, 124, 38), L"保存设置", fButton, true,
               g_app.hover == HIT_SAVE_SETTINGS, g_app.pressed == HIT_SAVE_SETTINGS, false);
}

void DrawHistory(Graphics& g) {
    DrawCard(g, R(232, 84, 746, 552));
    Text(g, L"最近优化", fCardTitle, kInk, R(256, 102, 220, 22));
    Text(g, L"保留最近 20 条真实结果", fCardSub, kMuted, R(256, 122, 400, 16));
    if (!g_app.history.empty()) {
        DrawButton(g, R(868, 100, 92, 28), L"清空记录", fSmall, false,
                   g_app.hover == HIT_CLEAR_HISTORY, g_app.pressed == HIT_CLEAR_HISTORY, false);
    }

    Text(g, L"时间", fTiny, kFaint, R(256, 150, 130, 14));
    Text(g, L"方式", fTiny, kFaint, R(390, 150, 90, 14));
    Text(g, L"可用内存变化", fTiny, kFaint, R(500, 150, 160, 14));
    Text(g, L"处理进程", fTiny, kFaint, R(700, 150, 90, 14));
    Text(g, L"耗时", fTiny, kFaint, R(850, 150, 110, 14), StringAlignmentFar);
    Pen divider(kLine, 1.0f);
    g.DrawLine(&divider, S(256), S(170), S(960), S(170));

    if (g_app.history.empty()) {
        Text(g, L"还没有优化记录", fBody, kFaint, R(256, 210, 500, 22));
        Text(g, L"点击「立即优化」后，这里会显示真实的内存变化。", fSmall, kFaint,
             R(256, 238, 500, 18));
        return;
    }

    const int count = std::min<int>(10, static_cast<int>(g_app.history.size()));
    for (int i = 0; i < count; i++) {
        const HistoryItem& item = g_app.history[i];
        const float y = 184.0f + i * 40.0f;
        Text(g, FormatTimeShort(item.timestamp), fHistory, kMuted, R(256, y, 120, 20));
        const std::wstring mode = item.deep ? L"强效" : (item.automatic ? L"自动" : L"智能");
        Color tagFill = item.deep ? kAmberPale : (item.automatic ? Color(238, 244, 241) : kMintPale);
        Color tagText = item.deep ? kAmber : (item.automatic ? kMuted : kMintDark);
        Pill(g, R(390, y - 2, 48, 20), tagFill, tagText, mode, fTiny);
        Text(g, L"+" + FormatBytes(item.freedBytes), fHistory, kMintDark, R(500, y, 160, 20));
        Text(g, std::to_wstring(item.trimmed) + L" 个", fHistory, kInk, R(700, y, 90, 20));
        Text(g, std::to_wstring(item.durationMs) + L" ms", fHistory, kFaint,
             R(850, y, 110, 20), StringAlignmentFar);
        if (i < count - 1) {
            Pen rowLine(Color(242, 246, 244), 1.0f);
            g.DrawLine(&rowLine, S(256), S(y + 29), S(960), S(y + 29));
        }
    }
}

void DrawToast(Graphics& g) {
    if (GetTickCount64() >= g_app.toastUntil || g_app.toastText.empty()) {
        return;
    }
    const float width = std::min(560.0f, std::max(220.0f, MeasureWidth(g, g_app.toastText, fToast) / g_scale + 36.0f));
    const RectF box((1000.0f - width) * 0.5f, 620.0f, width, 34.0f);
    RectF shadow = box;
    shadow.Offset(0, 2.0f * g_scale);
    FillRounded(g, shadow, 17, Color(35, 8, 30, 22));
    FillRounded(g, box, 17, Color(16, 42, 33));
    Text(g, g_app.toastText, fToast, Color(243, 255, 249), box,
         StringAlignmentCenter, StringAlignmentCenter);
}

void DrawAll(Graphics& g) {
    g.Clear(kBg);
    DrawSidebar(g);
    if (g_app.view == View::Overview) {
        DrawOverview(g);
    } else if (g_app.view == View::Settings) {
        DrawSettings(g);
    } else {
        DrawHistory(g);
    }
    DrawHeader(g);
    DrawToast(g);
}

void UpdateThresholdFromMouse(int lx, int ly) {
    (void)ly;
    float ratio = (static_cast<float>(lx) / g_scale - 390.0f) / 300.0f;
    ratio = std::max(0.0f, std::min(1.0f, ratio));
    int value = 50 + static_cast<int>(std::lround(ratio * 45.0f));
    value = std::max(50, std::min(95, value));
    if (value != g_app.edit.threshold) {
        g_app.edit.threshold = value;
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
    }
}

void SaveAndApplySettings() {
    g_app.settings = g_app.edit;
    bool fileOk = SaveSettings(g_app.settings);
    bool startupOk = UpdateStartupRegistration(g_app.settings.startWithWindows);
    if (!fileOk) {
        UI_ShowToast(L"设置保存失败，请检查磁盘权限");
    } else if (!startupOk && g_app.settings.startWithWindows) {
        UI_ShowToast(L"设置已保存，但开机启动注册失败");
    } else {
        UI_ShowToast(L"设置已保存");
    }
    g_app.lastAutoCheck = GetTickCount64();
    Tray_Update(true);
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void HandleAction(int hit) {
    if (hit == HIT_NONE) {
        return;
    }
    if (hit == HIT_MIN) {
        ShowWindow(g_app.hwnd, SW_MINIMIZE);
        return;
    }
    if (hit == HIT_CLOSE) {
        PostMessageW(g_app.hwnd, WM_CLOSE, 0, 0);
        return;
    }
    if (hit == HIT_GEAR || hit == HIT_NAV_SETTINGS) {
        UI_SetView(View::Settings);
        return;
    }
    if (hit == HIT_NAV_OVERVIEW) {
        UI_SetView(View::Overview);
        return;
    }
    if (hit == HIT_NAV_HISTORY) {
        UI_SetView(View::History);
        return;
    }
    if (hit == HIT_EXIT) {
        g_app.reallyExit = true;
        DestroyWindow(g_app.hwnd);
        return;
    }
    if (hit == HIT_OPTIMIZE) {
        UI_StartOptimize(false, false);
        return;
    }
    if (hit == HIT_DEEP) {
        UI_StartOptimize(true, false);
        return;
    }
    if (hit == HIT_AUTO_TOGGLE) {
        g_app.settings.autoEnabled = !g_app.settings.autoEnabled;
        SaveSettings(g_app.settings);
        UI_ShowToast(g_app.settings.autoEnabled ? L"自动优化已开启" : L"自动优化已关闭");
        Tray_Update(true);
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
        return;
    }
    if (hit == HIT_SET_AUTO) {
        g_app.edit.autoEnabled = !g_app.edit.autoEnabled;
    } else if (hit == HIT_SET_SMART) {
        g_app.edit.smartMode = !g_app.edit.smartMode;
    } else if (hit == HIT_SET_PURGE) {
        g_app.edit.autoPurgeStandby = !g_app.edit.autoPurgeStandby;
    } else if (hit == HIT_SET_STARTUP) {
        g_app.edit.startWithWindows = !g_app.edit.startWithWindows;
    } else if (hit == HIT_SET_STARTMIN) {
        g_app.edit.startMinimized = !g_app.edit.startMinimized;
    } else if (hit == HIT_SET_CLOSETRAY) {
        g_app.edit.closeToTray = !g_app.edit.closeToTray;
    } else if (hit == HIT_INTERVAL_MINUS) {
        g_app.edit.intervalMinutes = std::max(5, g_app.edit.intervalMinutes - 5);
    } else if (hit == HIT_INTERVAL_PLUS) {
        g_app.edit.intervalMinutes = std::min(120, g_app.edit.intervalMinutes + 5);
    } else if (hit == HIT_SAVE_SETTINGS) {
        SaveAndApplySettings();
    } else if (hit == HIT_RESET_SETTINGS) {
        g_app.edit = Settings();
        UI_ShowToast(L"已恢复默认，点「保存设置」生效");
    } else if (hit == HIT_CLEAR_HISTORY) {
        g_app.history.clear();
        SaveHistory(g_app.history);
        UI_ShowToast(L"优化记录已清空");
    }
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

}  // namespace

void UI_Init() {
    InitFonts();
    g_app.isAdmin = IsAdministrator();
    g_app.stats = ReadMemoryStats();
    g_app.lastOptimizeTick = GetTickCount64();
    g_app.lastAutoCheck = g_app.lastOptimizeTick;
}

void UI_Paint(HWND hwnd, HDC hdc) {
    RECT client = {};
    GetClientRect(hwnd, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) {
        return;
    }

    HDC memory = CreateCompatibleDC(hdc);
    HBITMAP bitmap = CreateCompatibleBitmap(hdc, width, height);
    HGDIOBJ oldBitmap = SelectObject(memory, bitmap);
    {
        Graphics graphics(memory);
        graphics.SetSmoothingMode(SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
        graphics.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        DrawAll(graphics);
        graphics.Flush(FlushIntentionSync);
    }
    BitBlt(hdc, 0, 0, width, height, memory, 0, 0, SRCCOPY);
    SelectObject(memory, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memory);
}

int UI_HitTest(int x, int y) {
    const float lx = x / g_scale;
    const float ly = y / g_scale;

    if (InRect(lx, ly, 950, 21, 28, 28)) return HIT_CLOSE;
    if (InRect(lx, ly, 914, 21, 28, 28)) return HIT_MIN;
    if (InRect(lx, ly, 872, 21, 30, 30)) return HIT_GEAR;

    if (InRect(lx, ly, 14, 222, 182, 38)) return HIT_NAV_OVERVIEW;
    if (InRect(lx, ly, 14, 266, 182, 38)) return HIT_NAV_HISTORY;
    if (InRect(lx, ly, 14, 310, 182, 38)) return HIT_NAV_SETTINGS;
    if (InRect(lx, ly, 22, 632, 160, 24)) return HIT_EXIT;

    if (g_app.view == View::Overview) {
        if (InRect(lx, ly, 764, 150, 196, 44)) return HIT_OPTIMIZE;
        if (InRect(lx, ly, 764, 202, 196, 38)) return HIT_DEEP;
        if (InRect(lx, ly, 764, 266, 196, 34)) return HIT_AUTO_TOGGLE;
    } else if (g_app.view == View::Settings) {
        if (InRect(lx, ly, 256, 132, 690, 42)) return HIT_SET_AUTO;
        if (InRect(lx, ly, 380, 178, 390, 34)) return HIT_THRESHOLD;
        if (InRect(lx, ly, 390, 210, 28, 30)) return HIT_INTERVAL_MINUS;
        if (InRect(lx, ly, 502, 210, 28, 30)) return HIT_INTERVAL_PLUS;
        if (InRect(lx, ly, 256, 338, 690, 38)) return HIT_SET_STARTUP;
        if (InRect(lx, ly, 256, 378, 690, 38)) return HIT_SET_STARTMIN;
        if (InRect(lx, ly, 256, 418, 690, 38)) return HIT_SET_CLOSETRAY;
        if (InRect(lx, ly, 256, 518, 690, 38)) return HIT_SET_SMART;
        if (InRect(lx, ly, 256, 552, 690, 38)) return HIT_SET_PURGE;
        if (InRect(lx, ly, 704, 614, 114, 38)) return HIT_RESET_SETTINGS;
        if (InRect(lx, ly, 832, 614, 124, 38)) return HIT_SAVE_SETTINGS;
    } else if (g_app.view == View::History) {
        if (InRect(lx, ly, 868, 100, 92, 28)) return HIT_CLEAR_HISTORY;
    }
    return HIT_NONE;
}

void UI_MouseMove(HWND hwnd, int x, int y) {
    if (g_app.sliderDragging) {
        UpdateThresholdFromMouse(static_cast<int>(x), static_cast<int>(y));
        return;
    }
    const int hit = UI_HitTest(x, y);
    if (hit != g_app.hover) {
        g_app.hover = hit;
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

void UI_MouseDown(HWND hwnd, int x, int y) {
    const int hit = UI_HitTest(x, y);
    g_app.pressed = hit;
    if (hit == HIT_THRESHOLD) {
        g_app.sliderDragging = true;
        SetCapture(hwnd);
        UpdateThresholdFromMouse(x, y);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

void UI_MouseUp(HWND hwnd, int x, int y) {
    if (g_app.sliderDragging) {
        g_app.sliderDragging = false;
        ReleaseCapture();
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    const int hit = UI_HitTest(x, y);
    const int pressed = g_app.pressed;
    g_app.pressed = HIT_NONE;
    if (pressed != HIT_NONE && hit == pressed) {
        HandleAction(hit);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

void UI_Timer(HWND hwnd) {
    const ULONGLONG now = GetTickCount64();
    g_app.stats = ReadMemoryStats();

    if (IsWindowVisible(hwnd)) {
        if (g_app.view == View::Overview && now - g_app.lastProcessTick > 3000) {
            UI_RefreshProcesses();
        }
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    Tray_Update();

    if (g_app.settings.autoEnabled && !g_app.optimizing &&
        g_app.stats.loadPercent >= g_app.settings.threshold) {
        const ULONGLONG interval = static_cast<ULONGLONG>(g_app.settings.intervalMinutes) * 60ull * 1000ull;
        if (now - g_app.lastOptimizeTick >= interval) {
            g_app.lastAutoCheck = now;
            UI_StartOptimize(false, true);
        }
    }
}

void UI_RefreshProcesses() {
    g_app.processes = ReadProcessList(5);
    g_app.lastProcessTick = GetTickCount64();
    if (g_app.hwnd != nullptr && IsWindowVisible(g_app.hwnd)) {
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
    }
}

void UI_ShowToast(const std::wstring& text, int milliseconds) {
    g_app.toastText = text;
    g_app.toastUntil = GetTickCount64() + static_cast<ULONGLONG>(milliseconds);
    if (g_app.hwnd != nullptr) {
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
    }
}

void UI_StartOptimize(bool deep, bool automatic) {
    if (g_app.optimizing) {
        return;
    }
    if (deep && !automatic) {
        const int answer = MessageBoxW(
            IsWindowVisible(g_app.hwnd) ? g_app.hwnd : nullptr,
            L"强效清理会整理所有可访问进程，包括当前正在使用的程序，并清理系统缓存。\n\n"
            L"过程中和清理后短时间内，前台程序可能出现卡顿、重新加载。\n\n"
            L"确定执行强效清理吗？",
            L"清忆 · 强效清理", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
        if (answer != IDYES) {
            return;
        }
    }

    g_app.optimizing = true;
    g_app.optimizeDeep = deep;
    g_app.optStatus = deep ? L"正在强效清理…" : L"正在整理后台进程…";
    if (g_app.worker.joinable()) {
        g_app.worker.join();
    }

    const bool smart = deep ? false : g_app.settings.smartMode;
    const bool purge = deep || (automatic && g_app.settings.autoPurgeStandby);
    const bool flushCache = deep;
    const int minWorkingSetMb = deep ? 0 : 8;
    if (g_app.hwnd != nullptr) {
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
    }
    Tray_Update(true);

    g_app.worker = std::thread([smart, purge, flushCache, minWorkingSetMb, deep, automatic]() {
        OptimizeResult result = OptimizeMemory(smart, purge, flushCache, minWorkingSetMb);
        result.deep = deep;
        result.automatic = automatic;
        auto* heap = new OptimizeResult(result);
        if (!PostMessageW(g_app.hwnd, WM_APP_OPTIMIZE_DONE,
                          automatic ? 1 : 0, reinterpret_cast<LPARAM>(heap))) {
            delete heap;
        }
    });
}

void UI_OptimizeDone(bool automatic, OptimizeResult* result) {
    if (g_app.worker.joinable()) {
        g_app.worker.join();
    }
    g_app.optimizing = false;
    if (result == nullptr) {
        return;
    }

    OptimizeResult value = *result;
    delete result;
    value.automatic = automatic;
    g_app.lastResult = value;
    g_app.hasLastResult = true;
    g_app.lastResultTime = static_cast<long long>(time(nullptr));
    g_app.lastOptimizeTick = GetTickCount64();

    HistoryItem item;
    item.timestamp = static_cast<long long>(time(nullptr));
    item.freedBytes = value.freedBytes;
    item.trimmed = value.trimmed;
    item.deep = value.deep;
    item.standby = value.standbyPurged;
    item.automatic = automatic;
    item.durationMs = static_cast<int>(value.seconds * 1000.0);
    g_app.history.insert(g_app.history.begin(), item);
    if (g_app.history.size() > 20) {
        g_app.history.resize(20);
    }
    SaveHistory(g_app.history);

    std::wstring message;
    if (value.trimmed == 0 && value.freedBytes == 0) {
        message = L"内存已经比较干净，没有找到需要整理的后台进程。";
    } else {
        message = L"已整理 " + std::to_wstring(value.trimmed) + L" 个后台进程，可用内存 +" +
                  FormatBytes(value.freedBytes);
        if (value.standbyPurged) {
            message += L"，待机缓存已清理";
        }
        if (value.cacheCleared) {
            message += L"，系统文件缓存已清理";
        }
    }
    if (value.needsAdmin) {
        message += L"（强效清理的待机/缓存部分需要管理员权限）";
    }

    if (automatic) {
        if (g_app.settings.notifications && value.freedBytes >= 32ull * 1024ull * 1024ull) {
            Tray_Notify(L"清忆 · 自动优化", message);
        }
        if (IsWindowVisible(g_app.hwnd)) {
            UI_ShowToast(message);
        }
    } else {
        if (IsWindowVisible(g_app.hwnd)) {
            UI_ShowToast(message, 4200);
        } else if (g_app.settings.notifications) {
            Tray_Notify(L"清忆 · 优化完成", message);
        }
        if (value.needsAdmin && value.deep) {
            if (IsWindowVisible(g_app.hwnd)) {
                MessageBoxW(g_app.hwnd,
                            L"强效清理的待机列表和系统文件缓存部分需要管理员权限。\n\n"
                            L"请关闭清忆，右键「清忆.exe」选择「以管理员身份运行」，"
                            L"再执行强效清理。\n\n本次已先完成所有可访问进程的工作集整理。",
                            L"需要管理员权限", MB_OK | MB_ICONINFORMATION);
            } else if (g_app.settings.notifications) {
                Tray_Notify(L"清忆 · 需要管理员权限",
                            L"强效清理的待机/缓存部分需要以管理员身份运行。",
                            NIIF_WARNING);
            }
        }
    }

    UI_RefreshProcesses();
    Tray_Update(true);
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void UI_SetView(View view) {
    g_app.view = view;
    if (view == View::Settings) {
        g_app.edit = g_app.settings;
    }
    if (view == View::Overview) {
        g_app.lastProcessTick = 0;
        UI_RefreshProcesses();
    }
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void UI_OnSettingsApplied() {
    Tray_Update(true);
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

bool UI_HandleDoubleClick(int x, int y) {
    (void)x;
    (void)y;
    return false;
}

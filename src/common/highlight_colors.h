#pragma once

#include <windows.h>

// The colors the user can pick in the tray's "Highlight color" menu for the
// suggestion bar's active middle slot (the one Space applies), each in a
// soft tint (dark text) and a strong version (white text). Shared by the
// tray (menu) and the text service (drawing); the choice itself travels via
// LanguageState.
namespace HighlightColors
{
    struct Bar { COLORREF top, bottom, ink, rim, accent, onAccent; };
    inline constexpr Bar Theme(unsigned id)
    {
        if (id == 2) return { RGB(248,246,242), RGB(217,231,229), RGB(14,58,69), RGB(21,81,95), RGB(21,81,95), RGB(255,255,255) };
        if (id == 1) return { RGB(44,44,44), RGB(44,44,44), RGB(248,248,248), RGB(71,71,71), RGB(96,205,255), RGB(0,30,44) };
        return { RGB(255,255,255), RGB(255,255,255), RGB(28,28,28), RGB(221,221,221), RGB(0,103,192), RGB(255,255,255) };
    }
    inline void Surface(HDC dc, RECT r, Bar b)
    {
        if (b.top == b.bottom)
        {
            auto old = SetDCBrushColor(dc, b.top);
            FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            SetDCBrushColor(dc, old);
            return;
        }
        int h = r.bottom-r.top;
        for (int i=0; i<h; ++i)
        {
            auto mix = [=](int a, int z) { return a + (z-a)*i/h; };
            SetDCBrushColor(dc, RGB(mix(GetRValue(b.top),GetRValue(b.bottom)),
                mix(GetGValue(b.top),GetGValue(b.bottom)),mix(GetBValue(b.top),GetBValue(b.bottom))));
            RECT line{r.left,r.top+i,r.right,r.top+i+1};
            FillRect(dc, &line, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
    }
    inline void Pill(HDC dc, RECT r, COLORREF fill, bool rounded = false)
    {
        int pad = (r.bottom-r.top)/10;
        InflateRect(&r,-pad,-pad);
        auto brush = SelectObject(dc, GetStockObject(DC_BRUSH));
        auto pen = SelectObject(dc, GetStockObject(NULL_PEN));
        SetDCBrushColor(dc,fill);
        int d = rounded ? (r.bottom-r.top)*4/5 : (r.bottom-r.top)/3;
        RoundRect(dc,r.left,r.top,r.right,r.bottom,d,d);
        SelectObject(dc,pen);
        SelectObject(dc,brush);
    }
    inline constexpr BYTE Opacity(unsigned level) { return level == 0 ? 217 : level == 1 ? 237 : 255; }
    struct Preset
    {
        const wchar_t *name;
        COLORREF soft;
        COLORREF strong;
    };

    // Index 0 is the default. The last entry follows the Windows accent
    // color instead of its fixed values (see Resolve).
    inline const Preset kPresets[] = {
        { L"White", RGB(255, 255, 255), RGB(255, 255, 255) },
        { L"Blue", RGB(207, 225, 255), RGB(10, 100, 216) },
        { L"Green", RGB(205, 236, 207), RGB(31, 138, 60) },
        { L"Yellow", RGB(255, 241, 168), RGB(201, 148, 0) },
        { L"Orange", RGB(255, 217, 184), RGB(217, 98, 11) },
        { L"Purple", RGB(228, 215, 255), RGB(107, 63, 209) },
        { L"Windows accent color", RGB(207, 227, 245), RGB(0, 120, 212) },
    };
    constexpr int kCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    constexpr int kAccent = kCount - 1;

    struct Colors
    {
        COLORREF fill;
        COLORREF text;
    };

    // Fill and text color for a preset; out-of-range falls back to the
    // default. White has no strong version. The accent entry reads the
    // current Windows accent (DWM's AccentColor, 0xAABBGGRR) and tints it
    // toward white for the soft version.
    inline Colors Resolve(int preset, bool strong)
    {
        if (preset < 0 || preset >= kCount)
            preset = 0;
        const COLORREF darkText = RGB(28, 28, 30);
        if (preset == 0)
            return { kPresets[0].soft, darkText };

        COLORREF strongColor = kPresets[preset].strong;
        COLORREF softColor = kPresets[preset].soft;
        if (preset == kAccent)
        {
            DWORD accent = 0;
            DWORD size = sizeof(accent);
            if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor",
                    RRF_RT_REG_DWORD, nullptr, &accent, &size) == ERROR_SUCCESS)
            {
                strongColor = RGB(accent & 0xFF, (accent >> 8) & 0xFF, (accent >> 16) & 0xFF);
                auto tint = [](BYTE c) { return static_cast<BYTE>(c + (255 - c) * 3 / 4); };
                softColor = RGB(tint(GetRValue(strongColor)), tint(GetGValue(strongColor)), tint(GetBValue(strongColor)));
            }
        }
        return strong ? Colors{ strongColor, RGB(255, 255, 255) } : Colors{ softColor, darkText };
    }
}

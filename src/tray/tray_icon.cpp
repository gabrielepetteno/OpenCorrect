#include "tray_icon.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Gdiplus;

namespace
{
    // The design is drawn on a 32-unit grid; Px converts to whole
    // pixels at the actual size so every edge lands on the pixel grid.
    int Px(double units, int size)
    {
        return static_cast<int>(std::lround(units * size / 32.0));
    }

    void AddRoundedRect(GraphicsPath &path, REAL x, REAL y, REAL width, REAL height, REAL radius)
    {
        REAL d = (std::min)(radius * 2, (std::min)(width, height));
        if (d <= 0)
        {
            path.AddRectangle(RectF(x, y, width, height));
            return;
        }
        path.AddArc(x, y, d, d, 180, 90);
        path.AddArc(x + width - d, y, d, d, 270, 90);
        path.AddArc(x + width - d, y + height - d, d, d, 0, 90);
        path.AddArc(x, y + height - d, d, d, 90, 90);
        path.CloseFigure();
    }

}

namespace TrayIcon
{
    Bitmap *Render(int size, Style style, bool enabled)
    {
        auto *bitmap = new Bitmap(size, size, PixelFormat32bppARGB);
        Graphics g(bitmap);
        g.Clear(Color(0, 0, 0, 0));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        // Whole-number coordinates are pixel edges, so the rectangles above
        // fill exact pixels instead of straddling two.
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

        // A distinct green circle with a white check mark. Gray when disabled.
        (void)style;
        const Color tileColor = enabled ? Color(255, 0x00, 0x80, 0x54) : Color(255, 0x77, 0x77, 0x77);
        SolidBrush tile(tileColor);
        g.FillEllipse(&tile, 0, 0, size, size);
        Pen check(Color(255, 255, 255, 255), static_cast<REAL>(size) / 8.0f);
        check.SetStartCap(LineCapRound);
        check.SetEndCap(LineCapRound);
        g.DrawLine(&check, Px(8, size), Px(16, size), Px(13, size), Px(21, size));
        g.DrawLine(&check, Px(13, size), Px(21, size), Px(24, size), Px(10, size));
        return bitmap;
    }

    HICON Create(int size, Style style, bool enabled)
    {
        Bitmap *bitmap = Render(size, style, enabled);

        // Straight-alpha 32-bit DIB + an (ignored) mask: the reliable way
        // to get per-pixel alpha into an HICON.
        BITMAPV5HEADER header{};
        header.bV5Size = sizeof(header);
        header.bV5Width = size;
        header.bV5Height = -size; // top-down
        header.bV5Planes = 1;
        header.bV5BitCount = 32;
        header.bV5Compression = BI_BITFIELDS;
        header.bV5RedMask = 0x00FF0000;
        header.bV5GreenMask = 0x0000FF00;
        header.bV5BlueMask = 0x000000FF;
        header.bV5AlphaMask = 0xFF000000;
        void *bits = nullptr;
        HDC screen = GetDC(nullptr);
        HBITMAP color = CreateDIBSection(screen, reinterpret_cast<BITMAPINFO *>(&header), DIB_RGB_COLORS, &bits, nullptr, 0);
        ReleaseDC(nullptr, screen);
        HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);

        HICON icon = nullptr;
        BitmapData data{};
        Rect all(0, 0, size, size);
        if (color != nullptr && mask != nullptr &&
            bitmap->LockBits(&all, ImageLockModeRead, PixelFormat32bppARGB, &data) == Ok)
        {
            for (int y = 0; y < size; ++y)
            {
                memcpy(static_cast<BYTE *>(bits) + y * size * 4,
                    static_cast<BYTE *>(data.Scan0) + y * data.Stride, size * 4);
            }
            bitmap->UnlockBits(&data);

            ICONINFO info{};
            info.fIcon = TRUE;
            info.hbmColor = color;
            info.hbmMask = mask;
            icon = CreateIconIndirect(&info);
        }
        if (color != nullptr)
            DeleteObject(color);
        if (mask != nullptr)
            DeleteObject(mask);
        delete bitmap;
        return icon;
    }

    bool TaskbarUsesLightTheme()
    {
        DWORD value = 0; // missing: older Windows, dark taskbar
        DWORD bytes = sizeof(value);
        RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &bytes);
        return value != 0;
    }

    int NotificationAreaIconSize()
    {
        HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
        UINT dpi = taskbar != nullptr ? GetDpiForWindow(taskbar) : 0;
        if (dpi == 0)
            dpi = GetDpiForSystem();
        return GetSystemMetricsForDpi(SM_CXSMICON, dpi);
    }
}

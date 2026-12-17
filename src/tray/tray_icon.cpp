#include "tray_icon.h"

namespace TrayIcon
{
    HICON Create(int size, bool enabled)
    {
        const auto id = enabled ? IDI_OPENCORRECT : IDI_OPENCORRECT_PAUSED;
        return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(id),
            IMAGE_ICON, size, size, LR_DEFAULTCOLOR));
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

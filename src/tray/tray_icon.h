#pragma once

// Keep the full-color group first for Explorer and taskbar shortcuts.
#define IDI_OPENCORRECT 101
#define IDI_OPENCORRECT_PAUSED 102

#ifndef RC_INVOKED
#include <windows.h>

namespace TrayIcon
{
    // Private handle. The notification area owner calls DestroyIcon.
    HICON Create(int size, bool enabled);
    int NotificationAreaIconSize();
}
#endif

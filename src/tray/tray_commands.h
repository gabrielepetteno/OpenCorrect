#pragma once

#include <windows.h>

// The tray window's commands (WM_COMMAND), shared by its menu and the
// settings window, which sends the same ones so both act alike.
namespace TrayCommands
{
    constexpr UINT kMenuIdEnglish = 1001;
    constexpr UINT kMenuIdGerman = 1002;
    constexpr UINT kMenuIdAutoStart = 1003;
    constexpr UINT kMenuIdExit = 1004;
    constexpr UINT kMenuIdEnabled = 1005;
    constexpr UINT kMenuIdShowPopup = 1006;
    constexpr UINT kMenuIdForgetAll = 1007;
    constexpr UINT kMenuIdCheckForUpdates = 1009;
    // The local diagnostics file (common/diagnostics.h).
    constexpr UINT kMenuIdDiagnostics = 1010;
    constexpr UINT kMenuIdDiagnosticsOpen = 1011;
    constexpr UINT kMenuIdDiagnosticsFolder = 1012;
    constexpr UINT kMenuIdDiagnosticsClear = 1013;
    constexpr UINT kMenuIdUpdateNow = 1014;
    constexpr UINT kMenuIdGuide = 1015;
    constexpr UINT kMenuIdAutoDetect = 1016;
    constexpr UINT kMenuIdSettings = 1017;
    // The app last in the foreground: excluded, or included again.
    constexpr UINT kMenuIdLastApp = 1018;
    constexpr UINT kMenuIdSpanish = 1019;
    constexpr UINT kMenuIdItalian = 1024;
    constexpr UINT kMenuIdWriting = 1025;
    constexpr UINT kMenuIdReview = 1026;
    // A language the user writes in, ticked or not: kMenuIdWrittenBase +
    // LanguageState::Language.
    constexpr UINT kMenuIdWrittenBase = 1020;
    // Highlight color: kMenuIdHighlightBase + preset index, and soft/strong.
    constexpr UINT kMenuIdHighlightStrong = 1099;
    constexpr UINT kMenuIdHighlightBase = 1100;
}

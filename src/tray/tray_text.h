#pragma once

#include <windows.h>
#include "../common/app_exclusions.h"

// The Windows UI language is independent of the text being corrected.
// All user-facing string choices must include an Italian translation.
namespace TrayText
{
    inline bool German() { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_GERMAN; }
    inline bool Italian() { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ITALIAN; }

    // Translate our generic console label without rewriting saved exclusions
    // or translating product names supplied by third-party applications.
    inline const std::wstring &AppName(const AppExclusions::App &app)
    {
        static const std::wstring console = L"Finestre della console (cmd, PowerShell)";
        return Italian() && app.exe == L"conhost.exe" ? console : app.displayName;
    }

    inline const wchar_t *Pick(const wchar_t *english, const wchar_t *german, const wchar_t *italian,
                               LANGID ui = GetUserDefaultUILanguage())
    {
        switch (PRIMARYLANGID(ui))
        {
        case LANG_ITALIAN: return italian;
        case LANG_GERMAN: return german;
        default: return english;
        }
    }
}

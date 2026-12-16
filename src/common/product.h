#pragma once

// Fork identity. User-data paths, COM identifiers, window classes and the
// update channel must remain separate from the upstream application.
namespace Product
{
    constexpr wchar_t kInternalName[] = L"CorrettoreItaliano";
    constexpr wchar_t kDisplayName[] = L"Correttore Italiano";

    // TSF language profile description. The profile is registered under the
    // speech category, which Windows doesn't list in the Win+Space keyboard
    // switcher (see src/tip/registration.cpp), so this shouldn't normally
    // be visible anywhere - if it ever shows up in that list, something
    // about the registration regressed.
    constexpr wchar_t kProfileName[] = L"Correttore Italiano";

    // The tray app's never-shown window (the installer closes the tray
    // through it - packaging/PredictiveInput.iss).
    constexpr wchar_t kTrayWindowClass[] = L"CorrettoreItalianoTrayWindow";

    // No update channel exists for the prototype. Never install upstream
    // updates into a fork: its executable and registration are different.
    constexpr wchar_t kUpdateManifestUrl[] = L"";
}

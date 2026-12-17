#pragma once

#include <windows.h>
#include <string>
#include <string_view>
#include <vector>

// The keys the user can change (the settings window's "Keys" page): two the
// bar listens to in every app (taking the right word, keeping the word as
// typed), two global ones the tray registers (autocorrect on/off, switching
// the language). Space accepts an active middle suggestion and isn't one of them.
//
// Saved in the registry (HKCU\Software\CorrettoreItaliano), each as one DWORD;
// the tray publishes the bar's two in shared memory (LanguageState::BarKeys).
namespace Shortcuts
{
    enum class Action
    {
        TakeRight,
        Keep,
        ToggleEnabled,
        SwitchLanguage,
        Count,
    };

    // A key with modifiers (MOD_CONTROL, MOD_SHIFT, MOD_ALT), or Ctrl or
    // Shift tapped on its own: vk VK_CONTROL or VK_SHIFT and no modifiers.
    struct Key
    {
        UINT vk = 0;
        UINT modifiers = 0;

        bool operator==(const Key &other) const { return vk == other.vk && modifiers == other.modifiers; }
        bool IsTap() const { return modifiers == 0 && (vk == VK_CONTROL || vk == VK_SHIFT); }
    };

    // Resolve a mouse click against the exact displayed slots. Tab belongs
    // to the host app, including when reading shortcuts from older builds.
    std::wstring_view ClickChoice(int index, std::wstring_view word, std::wstring_view middle,
                                  std::wstring_view right, const std::vector<std::wstring> &next);

    // WPF sends the real key only when the TSF key test requests it.
    bool RouteWpfSpace(std::wstring_view windowClass, Key key, bool visible, bool active,
                       std::wstring_view word, std::wstring_view middle);

    Key Default(Action action);

    // The saved key, or the default; a saved one that's no longer allowed
    // counts as the default too.
    Key Read(Action action);
    void Write(Action action, Key key);

    // One DWORD for the registry and shared memory: 0 is "the default".
    // Unpack checks only the shape (for the text service, on every key);
    // Read checks fully.
    DWORD Pack(Key key);
    Key Unpack(DWORD value, Action action);

    // "Strg", "Strg+Umschalt+Q", "Tab", "F2", in Windows' language.
    std::wstring Name(Key key, bool german, bool italian = false);

    // Whether key can do action, and if not, why (for the settings window).
    enum class Problem
    {
        None,
        TypesText,      // a letter, a digit, a mark: typing would trigger it
        Reserved,       // Space, Enter, Backspace, Delete, the arrows and the like
        NeedsModifier,  // a global shortcut needs Ctrl or Alt (or is an F key)
        NotATap,        // Alt or Windows on their own open menus
        TakenByOther,   // another action has it
    };
    Problem Check(Action action, Key key);

    // The action that has key now, other than action itself; Count if none.
    Action Holder(Key key, Action except);

    // For the tray: RegisterHotKey's arguments for a global shortcut.
    UINT HotkeyModifiers(Key key);
}

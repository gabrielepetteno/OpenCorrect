# Windows central suggestion on Tab

Goal: let the user opt in to plain Tab accepting the displayed central completion or next word with a single trailing space.

- [x] Exercise the selection rules in tests/prediction_tests.cpp with hidden, empty, modified, disabled, current and next-word cases. Run the Release test target and confirm the missing function.
- [x] Reuse the shown candidate in src/tip/text_service.cpp with a fresh caret check. Keep Esc, modifier combinations, excluded apps, focus changes and refused edits safe.
- [x] Add a per-user switch on the Keys page in src/tray/settings_window.cpp using the existing registry helpers in src/common/language_state.cpp. Respect existing shortcuts in src/common/shortcuts.cpp.
- [x] Document in both installation guides. Run scripts/build.ps1 -Config Release and regression checks. Update only the two installed binaries, retaining backups in Program Files. Verify the activated setting, process and registered service. No public release.

## Verification

The Release build passed 1,131 checks. Installer, context, release link and macOS bundle checks passed. The local Semgrep command timed out. A narrower text search for system calls found none.

In a fresh Windows WPF editor with the installed service, targeted key messages verified completion of `anch` plus a single trailing space, literal Tab after Esc, and insertion of a next word plus one space after `Torno a `. This did not test a browser or Codex. Both installed binaries matched the Release hashes, and the previous pair was preserved with the suffix `.pre-tab`. The user option was enabled through the settings window.

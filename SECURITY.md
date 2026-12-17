# OpenCorrect security

OpenCorrect is an experimental independent fork of [TapCorrect](https://github.com/tapcorrect/TapCorrect). There is no supported stable release or automatic update channel for this fork.

The Windows text service runs inside host processes and can access text in supported fields. Use synthetic input for testing. Keep diagnostics and typed-text logging off. Never register the service DLL from a user-writable build folder.

On macOS, the input source processes text while selected. It reads up to 96 UTF-16 units before the caret and can inspect the next unit to avoid editing inside a word. It declines active secure input, existing marked text and selections. Use your normal keyboard for sensitive fields. The Mac app uses InputMethodKit without a global event monitor or clipboard access.

The Windows preview has no publisher signature. The macOS preview uses an ad hoc signature and has no Developer ID signature or Apple notarization. [Verify the package](docs/INSTALL.md#verification) before use. Keep operating system protections enabled.

Please use [private vulnerability reporting](https://github.com/gabrielepetteno/OpenCorrect/security/advisories/new) if available. Otherwise, contact [the maintainer](https://github.com/gabrielepetteno) to arrange a private channel. Never post credentials, private text, crash dumps or exploit details in public issues.

Report problems in the original project to [TapCorrect](https://github.com/tapcorrect/TapCorrect/security/policy).

## Personal memory

Windows stores opt-in preferences under `HKCU\Software\CorrettoreItaliano\TypingMemory`. macOS uses the `Profile` value in the input method’s UserDefaults. The two profiles are independent. Up to 256 hashed word/choice, word/mark and undone replacement pairs with counters survive restarts. This feature stores no sentence log and sends no text to a server. Hashes are deterministic. Someone with access to the profile could test guesses. Treat registry exports as private.

Disabling memory stops its use and preserves the entries. On Windows choose **General → Reset personal memory**. On macOS choose **Impostazioni OpenCorrect… → Azzera memoria…**. Clear preferences before uninstalling if you want to remove them. Windows learned words in `learned_words.txt` have their own controls. Never attach personal profiles, learned words or typing logs to public reports.

# OpenCorrect security

OpenCorrect is an experimental independent fork of [TapCorrect](https://github.com/tapcorrect/TapCorrect). There is no supported stable release or automatic update channel for this fork.

The Windows text service runs inside host processes and can access text in supported fields. Use synthetic input for testing. Keep diagnostics and typed-text logging off. Never register the service DLL from a user-writable build folder.

Please use [private vulnerability reporting](https://github.com/gabrielepetteno/OpenCorrect/security/advisories/new) if available. Otherwise, contact [the maintainer](https://github.com/gabrielepetteno) to arrange a private channel. Never post credentials, private text, crash dumps or exploit details in public issues.

Report problems in the original project to [TapCorrect](https://github.com/tapcorrect/TapCorrect/security/policy).

## Personal memory

The native tray offers an opt-in preference store under `HKCU\Software\CorrettoreItaliano\TypingMemory`. Up to 256 hashed word/choice, word/mark and undone replacement pairs with counters survive restarts. This feature stores no sentence log and sends no text to a server. Hashes are deterministic. Someone with access to the profile could test guesses. Treat registry exports as private.

Disabling memory stops its use and preserves the entries. **General → Reset personal memory** clears these preferences. Learned words in `learned_words.txt` have their own controls. Never attach personal profiles, learned words or typing logs to public reports.

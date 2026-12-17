# OpenCorrect security

OpenCorrect is an experimental independent fork of [TapCorrect](https://github.com/tapcorrect/TapCorrect). There is no supported stable release or automatic update channel for this fork.

The Windows text service runs inside host processes and can access text in supported fields. Use synthetic input for testing. Keep diagnostics and typed-text logging off. Never register the service DLL from a user-writable build folder.

On macOS, the input source processes text while selected. It reads up to 96 UTF-16 units before the caret and can inspect the next unit to avoid editing inside a word. It declines active secure input, existing marked text and selections. Use your normal keyboard for sensitive fields. The Mac app uses InputMethodKit without a global event monitor or clipboard access.

The Windows preview has no publisher signature. The macOS preview uses an ad hoc signature and has no Developer ID signature or Apple notarization. [Verify the package](docs/INSTALL.md#verification) before use. Keep operating system protections enabled.

Please use [private vulnerability reporting](https://github.com/gabrielepetteno/OpenCorrect/security/advisories/new) if available. Otherwise, contact [the maintainer](https://github.com/gabrielepetteno) to arrange a private channel. Never post credentials, private text, crash dumps or exploit details in public issues.

Report problems in the original project to [TapCorrect](https://github.com/tapcorrect/TapCorrect/security/policy).

## Offline writing tools in Preview 4

The opt-in review editor works only on explicitly entered text (up to 16,000 UTF-16 units). Closing clears the draft. The review does not upload, learn from or save the draft. The rule editor stores only the directives you save in plain text, so never put secrets in them. Windows uses `HKCU\Software\CorrettoreItaliano\Writing`, macOS uses the input source’s `WritingConfig` preference. Clearing and saving the editor removes saved rules. Optional aggregate counters for accepted and reverted corrections are independent of personal memory. Disabling the counters retains their totals until reset. With memory enabled, rejected short phrases may also create deterministic preference hashes. Application modes match executable names or bundle identifiers locally. Existing sensitive-field and application exclusions still apply.

## Personal memory

Windows stores opt-in preferences under `HKCU\Software\CorrettoreItaliano\TypingMemory`. macOS uses the `Profile` value in the input method’s UserDefaults. The two profiles are independent. Up to 256 hashed word/choice, word/mark and undone replacement pairs with counters survive restarts. This feature stores no sentence log and sends no text to a server. Hashes are deterministic. Someone with access to the profile could test guesses. Treat registry exports as private.

Disabling memory stops its use and preserves the entries. On Windows choose **General → Reset personal memory**. On macOS choose **Impostazioni OpenCorrect… → Azzera memoria…**. Clear preferences before uninstalling if you want to remove them. Windows learned words in `learned_words.txt` have their own controls. Never attach personal profiles, learned words or typing logs to public reports.

### Windows sequence learning

The new switch is off by default and also requires personal memory, Italian and Space completion. It reuses TSF events for the focused editor. It adds no global keyboard monitor, clipboard reader, network client or training log. Declared private, password and structured input scopes are skipped by the existing prose check. Applications may omit or mislabel scopes. Treat the feature as sensitive and disable it or exclude the application when appropriate.

A manually finished word is held provisionally until the next qualifying key. Navigation, immediate Backspace or Esc, paste shortcuts and focus changes break the sequence. A sample can reinforce a dictionary target on its own and after one or two confirmed words. The model stores dictionary indices, fingerprints, context hashes, capped counters and last-use days. The local profile holds at most 1,024 entries. It can reveal frequent phrases even without a transcript.

The worker encrypts the additional `PersonalV1` registry value under the same key with current-user DPAPI. Software running as that user may decrypt it. This protection does not extend to legacy preferences or the separate learned dictionary. Missing, damaged or incompatible data never triggers plaintext storage. A settings generation change rejects stale writes. Active editors refresh settings on subsequent activity, normally within a second. Reset clears the additional profile too. Explicitly clear it before downgrading to a version that does not know this format.

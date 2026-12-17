# Italian prototype — development only

This work is not an installable release. The fork uses distinct service
and profile identifiers, product name and user-data paths; its upstream
update channel is disabled. The inherited installers and registration
scripts are intentionally blocked while isolation is reviewed. Do not
register the development DLL: it runs inside other applications, and a
writable development directory would be unsafe. A separate experimental
installer has been compiled and exercised on one development PC; it is not
a release. Complete identity review, safer updates and wider end-to-end
testing are still required.

Italian is connected as a fourth language in the development sources. The
dictionary is experimental and may contain invalid spellings. It combines the
first 49,004 letter-only forms in FrequencyWords `it_full.txt` with additional
forms attested at least 30 times in the Italian Wikipedia frequency list,
stopping at 120,000 entries. The counts are built with
`scripts/make_word_counts.ps1`; the extra known-forms file is built from the
MIT-licensed word list identified in `THIRD_PARTY_NOTICES.md`. Explicit
contraction rules take precedence over known-form protection.
Regenerate the three derived files with PowerShell 7:

```powershell
./tools/dictionaries/build_it_IT.ps1 -FrequencyWords <it_full.txt> `
  -WikipediaCounts <itwiki-2022-08-30.txt> -KnownForms <660000_parole_italiane.txt>
```

The script does not overwrite the hand-maintained abbreviations, names or
contractions files. The sources and their hashes must be checked before use.

On 1,000 Tatoeba Italian sentences (IDs divisible by 10, first 1,000 in the
download), the experimental audit changed 8 of 6,190 tokens. This is not a
representative estimate, and includes possible errors and proper names in
the source. A generated adjacent-key typo audit reported 3,321 of 3,382
corrected, excluding 216 mutations that were already real words. These
measurements do not establish suitability for production or protect against
errors in different applications, language mixtures or user vocabulary.
On the next 1,000 sentences selected by the same rule, the audit initially
changed 15 of 6,467 tokens. After adding protection for some attached
pronouns, it changed 6; the adjacent-key audit corrected 3,424 of 3,543
mutations, with 215 additional mutations already recognised as words. On a
third set of 1,000 sentences not used for those adjustments, 8 of 6,314
tokens changed, and 3,374 of 3,456 adjacent-key mutations were corrected,
with 211 mutations already recognised as words. After a further fix for
regular first-person verbs, the same third set changed 7 of 6,314 words and
corrected 3,370 of 3,456 mutations; that set is no longer an independent
holdout for the final revision. Some changes still affect
proper names and valid forms; these small samples do not establish that the
prototype is reliable enough for automatic correction.

In a four-language detection audit, starting with English selected detected
3,214 of 6,192 words as Italian and produced 813 changed words. Starting
with Italian selected detected all 6,192 as Italian and changed 8. The audit
does not simulate the typed-word tracking used by the text service, so an
end-to-end test is still needed. The English-to-Italian transition is a
release blocker: do not enable or distribute this build as a typing service
until language switching and the remaining unwanted replacements are assessed.

The upstream unit test for installer download cleanup failed once during
development and passed on rerun; its intermittent failure remains unexplained.
A previous build changed immobilizzo to immobilizza in Notepad. The engine
now has a regression test for that case. The experimental installer refuses
existing installations. In-place upgrades, uninstall and rollback still
need testing. Never replace a mapped DLL while host apps are running.
### Optional Italian completion on Space (local build, 2026-12-17)

In General, enable **Completa con Spazio** and show the suggestion bar.
For example, type `prog` and wait for `programma` in the middle, then press
Space. Esc dismisses the bar before acceptance or reverts the most recent
correction immediately afterwards. Backspace deletes normally. Typing a
period directly after accepting replaces the trailing space.
The extension requires a visible, matching suggestion, at least three letters
and an unprotected prefix. For frequency-list entries the candidate must be
at least 500 times as frequent (200 for context or personal preferences). Valid words and ambiguous prefixes can
therefore stay unchanged. Disabling the option restores the original rules.

Restart host applications after a service update. An existing process may still use the old DLL.

### Context and appearance

Italian mobile mode uses the previous word to rank dictionary candidates.
A bounded per-engine counter favors dictionary words after three uses. It
does not persist across app restarts. The separate learned-words feature
still has its own persistent file. After a recognized word and a space,
click one of three local suggestions (try "buona " or "grazie "). Unlisted
contexts may show no bar. Next-word insertion checks the preceding text
and a collapsed selection. Space alone does not accept a next word.

In **Barra suggerimenti** choose Chiaro, Notte or HireFast.
The first swatch follows the theme. Opacity applies to the actual window
including text. The settings preview shows colors and size at full opacity.
Glass uses gradients and alpha blending without backdrop blur.

Inputs used for this experiment:

- FrequencyWords `it_full.txt`, SHA-256 `b23b0c6a3f59c1dac7caa667b9df5699e95323fee20a05f343c7d7dae73c4be`.
- Wikipedia frequencies `itwiki-2022-08-30.txt`, SHA-256 `8b635861b251145fb67e650c7b603f5bd5986651d48dd258240e00edfde7302e`.
- napolux Italian word list, SHA-256 `1fc0688a5cc60366d9e849580d1fe9f87fe7bf4c8c996f2d2e640ada3610bc03`.
- Tatoeba Italian export, SHA-256 `84881101f51be88d26d4e5d8d9652595d853d77b2e09299d419edbbd54b26518`.

### Windows bar visual revision
The night preview uses a flat charcoal background, a semibold center and a cyan fill only when Space accepts the suggestion. Outer quotes are hidden. Run bar_shot.exe with a PNG path to compare passive and active states. Tested switching to Notte and restoring Chiaro.
For the rounded white variant use bar_shot.exe white.png --light. Night mode retains its original corner radius.

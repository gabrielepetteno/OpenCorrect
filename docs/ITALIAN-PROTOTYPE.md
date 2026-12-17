# Italian prediction and Windows preview

## OpenCorrect 2.0 preview

The [Windows x64 package](INSTALL.md#windows) in the joint [Windows and macOS release](../README.md) includes the native tray and text service. For an isolated editor, run `scripts/preview.cmd` after building the panel. It passes
`--white-preview`, so changing settings in the window leaves the installed service alone.
Close the window to end the trial. A normal panel launch can change startup and appearance.

### What changed

- The detector reuses dictionary lookups across language pairs. For Italian transitions,
  two clear votes or a strong opening word can override the default. Ambiguous foreign
  words may stay clickable without being inserted on Space. Typed history is cleared
  when the focused document changes. Short, ambiguous openings still pose a challenge.
- The Italian engine skips path, handle and identifier fragments. Weak edits of
  capitalized words and likely diminutives remain optional. Matching a frequent
  adjective to `giornata` works in the native library and the preview.
- Weighted Damerau–Levenshtein remains the typo scorer. Once a candidate leads,
  the engine skips entries whose best possible score, even with full confidence
  and maximum frequency weight, cannot beat it. For `messagigo` this cut full
  comparisons from 3,969 to 1,927 while preserving `messaggio`.
- Next-word prediction uses a sorted index of the last two dictionary words,
  falling back to one word and then built-in choices. Some greetings retain
  curated results. Suggestions require an explicit choice. This model never
  inserts a predicted next word on Space alone.
- The preview obtains punctuation behavior and completion mode from the C++ engine.
  It simulates an editor. The WPF panel and native tray remain separate.

### Reproduce the local experiment

Use the original Tatoeba `ita_sentences.tsv` export (decompressed SHA-256
`48e5bdd737be3ed7d2f450c393cc54e270e5cc1f1a6ba781ed1057c13c335341`).
The Python 3.10+ trainer reads only the supplied corpus and bundled dictionary.
Keep the source outside Git. Run from the repository root in a fresh PowerShell session.
The installer and Git include the reviewed public index from `resources/dictionaries/it_IT_context.bin`.
See [data sources and attribution](../THIRD_PARTY_NOTICES.md). The trainer writes
`build/trained/it_IT_context.bin` separately. Compare the SHA-256 values before evaluating the bundled file.

```powershell
python -B tests/test_context.py
python -B tools/dictionaries/build_context.py C:\data\ita_sentences.tsv
$env:OC_REQUIRE_CONTEXT = '1'
pwsh -NoProfile -File scripts/build.ps1 -Config Release
pwsh -NoProfile -File tests/check_fork_installer.ps1
dotnet build src/panel/OpenCorrect.csproj -c Release -o build/panel
Push-Location build/panel
dotnet OpenCorrect.Settings.dll --check --white-preview
Get-Content esito.txt
Pop-Location
$env:PI_DETECT_LANGUAGES = 'en,de,es,it'
$env:PI_DETECT_TYPED = '1'
$env:PI_DETECT_MOBILE = '1'
.\build\bin\prediction_tests.exe --detect it build/it_context_eval.txt en
.\build\bin\prediction_tests.exe --next it build/it_context_eval.txt
foreach ($kind in 'neighbor','swap','drop','double') {
    $env:PI_TYPO_KIND = $kind
    .\build\bin\prediction_tests.exe --typos it build/it_context_eval.txt
}
```

The trainer reserves IDs divisible by 10 and excludes case-folded duplicate
sentences in the training split. Similar translations and variants can still overlap.
Out of 997,365 input rows it reserved 99,929. It drops continuations seen fewer
than three times, backs off for sparse rows and keeps 32,768 contexts. The
655,376-byte file contains one-based dictionary IDs and checksums, with SHA-256
`a2de805d29ad3327521ba7556f39f298152adbbb2b5761b9300b467dbce28fbe`
for this run. A missing file, bad length, checksum mismatch, wrong dictionary,
unsorted keys or invalid IDs leave the built-in choices in effect. Checksums
detect stale or corrupt data. They do not authenticate the file.

### Measurements on Windows x64, Release

On the original first 1,000 Italian sentences, with four languages enabled and
English selected, the detector chose Italian for 5,324 of 6,192 tokens (86.0%),
up from 3,214 (51.9%) at da831f9. Active replacements fell from 813 to 7.
With Italian selected, 6,191 tokens were classified as Italian and two changed.
In the original single-language adjacent-key audit 3,298 of 3,382 mutations
were recovered in both builds. A run averaged 743 microseconds before and
322 after. Timings vary with machine load and exclude host, TSF and rendering.

| Evaluation | Development set, sentences 3001–4000 | Final check, sentences 4001–5000 |
| --- | ---: | ---: |
| Changed tokens, English selected | 9 / 6,194 | 5 / 5,718 |
| Changed tokens, Italian selected | 2 / 6,194 | 3 / 5,718 |
| Italian detected, English selected | 83.8% | 85.0% |
| Correct next word in first position | 773 / 5,077 | 717 / 4,626 |
| Correct next word anywhere in three | 1,442 / 5,077 | 1,303 / 4,626 |
| Adjacent-key mutations recovered | 3,238 / 3,316 | 2,985 / 3,052 |

Both sets use the held-out ordering. Detection replays original prefixes and
typed history in mobile mode without feeding edits back into later words.
Changed tokens can include legitimate edits. Next-word trials count spaces
between alphabetic characters, including missed suggestions. On the development
set the built-in choices alone scored 96 of 5,077 in the top three. The model
lookup took 1.2 microseconds at p95 in the final check. The single-language
typo audit excludes mutations that are already dictionary words and uses
a synthetic prefix. On the development set it recovered 98.6% of swaps,
95.8% of duplications and 79.9% of dropped letters. These are measurements on
sentence samples, not estimates of accuracy on personal or professional text.

### Release checks still required

The local run passed 1,101 native checks including model presence and personal memory, Python's
synthetic training fixture, the installer checks and both WPF check modes.
Inno Setup compiled the preview package. The workflow now builds and tests
the fork without invoking the blocked upstream installer scripts. See the [Windows build history](https://github.com/gabrielepetteno/OpenCorrect/actions/workflows/build.yml)
and [Mac build history](https://github.com/gabrielepetteno/OpenCorrect/actions/workflows/macos.yml). Keep automatic switching off for everyday Italian
until live host tests cover fast typing, paste, focus changes, multilingual
sentences and punctuation. Test installation, mapped DLL upgrades, rollback,
uninstall and signing separately. There is no stable 2.0 release yet.

## Historical prototype notes

These notes describe the earlier development prototype. The fork uses distinct service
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

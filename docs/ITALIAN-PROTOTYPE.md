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
Windows Sandbox was not present on the host (Windows edition reported Core).
There is a registered VMware VM, but it belongs to the user and was not
started or modified for this experiment. At the user's request an older
experimental build was installed under Program Files on the development PC.
In Notepad, `abbandoare` became `Abbandonare` and Backspace restored the
original; however, `immobilizzo` incorrectly became `Immobilizza`. The tray
was stopped. A source change for the latter case passes an engine test but
has not been installed or re-tested in the Windows text service. The
experimental installer does not yet support safe in-place updates of loaded
DLLs; never overwrite a service DLL loaded by running applications. The
current installer source refuses an existing installation, fixes the target
directory in the wizard and requests the fork tray to exit on uninstall.
These are statically checked and compile, but have not yet been exercised
end to end. The installer used on the development PC predates these guards.

Inputs used for this experiment:

- FrequencyWords `it_full.txt`, SHA-256 `b23b0c6a3f59c1dac7caa667b9df5699e95323fee20a05f343c7d7dae73c4be`.
- Wikipedia frequencies `itwiki-2022-08-30.txt`, SHA-256 `8b635861b251145fb67e650c7b603f5bd5986651d48dd258240e00edfde7302e`.
- napolux Italian word list, SHA-256 `1fc0688a5cc60366d9e849580d1fe9f87fe7bf4c8c996f2d2e640ada3610bc03`.
- Tatoeba Italian export, SHA-256 `84881101f51be88d26d4e5d8d9652595d853d77b2e09299d419edbbd54b26518`.

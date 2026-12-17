# OpenCorrect

**Apple silicon** · [Experimental macOS 27 input source and build instructions (Italian)](macos/README.md). The Windows installer below is separate.

**Offline Italian autocorrect and predictive typing for Windows**

OpenCorrect is an independent fork of [TapCorrect](https://github.com/tapcorrect/TapCorrect) by Arthur Engelmann. [Gabriele Pettenò](https://github.com/gabrielepetteno) maintains this fork and its Italian language support.

[Leggi in italiano](README.it.md) · [Try the preview](#try-the-preview) · [What's different](docs/COMPARISON.md) · [Report a typing issue](https://github.com/gabrielepetteno/OpenCorrect/issues/new)

Type `perche` and press **Space** to get `perché`. Start typing `anch` and the suggestion bar can finish `anche`. After `buona `, click **giornata**, **serata** or **fortuna** to insert the next word. All three actions run locally without an account, API key or cloud model.

| Light | Night |
| :---: | :---: |
| ![White Windows suggestion bar showing Italian word completion](docs/images/Barra-Bianca.png) | ![Dark Windows suggestion bar showing Italian word completion](docs/images/Barra-Notte.png) |

**[Download OpenCorrect 2.0 Preview for Windows x64](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview)** · Free and open source

The unsigned installer requires administrator approval and a clean installation. Check the download against `SHA256SUMS.txt`. Launch OpenCorrect from Start, open settings from the tray, select **Italiano** and enable the bar and **Completa con Spazio**. Reopen your editor. Compatibility varies by application.

**Personal memory** is optional and off by default. In the tray, use **General → Personal memory** to remember repeated corrections undone with Esc, next-word choices and punctuation preferences across restarts. Reset it on the same page. [Local storage and limits](SECURITY.md#personal-memory).

## What the fork adds

- **Italian spelling correction.** A 120,000-entry frequency list ranks candidates. Additional word forms protect valid spellings, including inflected verbs and attached pronouns such as `immobilizzo` and `riscrivilo`.
- **Predictive text for a physical keyboard.** Optional completion on Space, local ranking by the previous word and three clickable next-word suggestions for supported Italian contexts. The [2.0 preview](docs/ITALIAN-PROTOTYPE.md#opencorrect-20-preview) includes an offline model that looks back up to two words. Without it, a small built-in phrase list remains available.
- **Editing controls.** Space accepts a highlighted completion. Esc dismisses it or immediately restores the original. Backspace deletes normally. A period or comma after an accepted correction can replace the trailing space.
- **Personalization.** Repeated dictionary words can move up the ranking after three uses in the same engine session. Choose a light, dark or petrol-colored theme, text size, highlight and opacity.

TapCorrect provides the native text service, core prediction engine, tray app and original English, German and Spanish support. See [the upstream baseline](https://github.com/tapcorrect/TapCorrect/tree/fb3277f8fa787df167601b1d09c5275247de1d47) and [the comparison with other Windows typing assistants](docs/COMPARISON.md).

## Try the preview

Use Windows x64, PowerShell 7, Visual Studio 2022 with Desktop development with C++ including CMake and Ninja, and the .NET 10 SDK. Run from a normal user shell.

```powershell
git clone https://github.com/gabrielepetteno/OpenCorrect.git
cd OpenCorrect
pwsh -NoProfile -File scripts/build.ps1 -Config Release
dotnet build src/panel/OpenCorrect.csproj -c Release -o build/panel
.\build\panel\OpenCorrect.Settings.exe --white-preview
```

In **Prova di scrittura**, try `voglio anch` followed by Space. The preview leaves startup and tray settings untouched. [Panel details and checks](src/panel/README.md).

![OpenCorrect Windows settings with a dark Italian suggestion bar](docs/images/settings.png)

## Privacy and limitations

Local prediction uses dictionaries, rules and Italian n-gram statistics. Session frequency counts expire when the engine closes. Personal memory uses a separate local profile. The separate learned-word feature can save individual words locally. The installed TSF component processes text inside supported apps. Keep diagnostic logging disabled for everyday writing.

For Italian tests select **Italiano** and turn automatic language detection off. Switching from English can cause unwanted changes. Names, valid words and app-specific text fields still need testing. See [audit results, dictionary sources and release blockers](docs/ITALIAN-PROTOTYPE.md).

Do not register a development DLL or use the inherited TapCorrect packaging workflow to install this fork. The experimental installer refuses in-place upgrades. Upstream automatic updates are disabled.

## Contribute

A useful [issue](https://github.com/gabrielepetteno/OpenCorrect/issues/new) includes a short invented phrase, language, app, keys pressed, actual result and expected result. Reports in English and Italian are welcome. Read [CONTRIBUTING](CONTRIBUTING.md) and [SECURITY](SECURITY.md).

Code is licensed under [GPL-3.0](LICENSE). Dictionaries have their own [licenses and attribution](THIRD_PARTY_NOTICES.md). OpenCorrect is maintained independently of TapCorrect.

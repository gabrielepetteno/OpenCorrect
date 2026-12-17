# OpenCorrect

**Local build 2.0.0-preview.4** adds 410 explicit Italian corrections, phrase suggestions with Esc undo, opt-in local counters, application profiles and on-demand Italian text review. See the [Italian usage guide](docs/PREVIEW4.it.md). The downloads below are the last published builds.

**Offline Italian autocorrect, word completion and next-word prediction for Windows and macOS.** Free and open source.

[Leggi in italiano](README.it.md) · [Installation](docs/INSTALL.md) · [Release notes](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.3) · [Report a typing issue](https://github.com/gabrielepetteno/OpenCorrect/issues/new)

Type `voglio anch` and press **Space** when **anche** is highlighted. Type `Buona ` and choose **giornata**, **serata** or **fortuna**. The engine runs on your device without an account, API key or cloud model.

## Download OpenCorrect 2.0

| Platform | Download | Before installing |
| --- | --- | --- |
| Windows 10 or 11 x64 | [Windows Preview 3 (.exe)](https://github.com/gabrielepetteno/OpenCorrect/releases/download/v2.0.0-preview.3/OpenCorrect-2.0.0-preview.3-Windows-x64-Setup.exe) | Unsigned. Requires administrator approval and a clean install. [Windows steps](docs/INSTALL.md#windows) |
| macOS 27 on Apple silicon | [Mac Preview 2 (.zip)](https://github.com/gabrielepetteno/OpenCorrect/releases/download/v2.0.0-preview.2/OpenCorrect-2.0.0-preview.2-macOS-arm64.zip) | Ad hoc signed, without Developer ID or notarization. [Mac steps](docs/INSTALL.md#macos) |

[SHA-256 Mac](https://github.com/gabrielepetteno/OpenCorrect/releases/download/v2.0.0-preview.2/SHA256SUMS.txt) · [SHA-256 Windows](https://github.com/gabrielepetteno/OpenCorrect/releases/download/v2.0.0-preview.3/SHA256SUMS.txt) · [Verify the download](docs/INSTALL.md#verification) · [Preview 2](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.2)

Both packages are experimental. The Mac build has been tested on macOS 27.0.1. Interactive use on 27.3 still needs verification. Support varies by editor.

| Windows · Light | Windows · Night |
| :---: | :---: |
| ![Light suggestion bar](docs/images/Barra-Bianca.png) | ![Dark suggestion bar](docs/images/Barra-Notte.png) |

## Typing in Italian

| Action | Result |
| --- | --- |
| Type `1 perche` and press Space | Corrects the missing accent to `1 perché`. |
| Type `Oggi è una splendida giorn` | Offers **giornata**. Space accepts an active center suggestion. |
| Press Esc immediately after an automatic correction | Restores the original spelling. |
| Press Backspace after a completion | Removes the space and keeps the accepted word. |
| Type a period right after the accepted space | Replaces that space with the period. |
| Click a proposed next word | Inserts it. Space alone leaves next-word choices untouched. |

The shared engine uses a 120,000-entry Italian frequency list, additional word forms and a local model of up to two preceding words. [Measurements and limitations](docs/ITALIAN-PROTOTYPE.md) cover the Italian engine. Individual apps can handle typing differently.

## What differs by platform

| | Windows | macOS |
| --- | --- | --- |
| Integration | Text Services Framework and a notification area app | Selectable InputMethodKit input source |
| Settings | Tray icon → General | Input menu → Impostazioni OpenCorrect… |
| Appearance | Themes, highlight, text size and opacity | Native AppKit panel and system appearance |
| Languages | Italian plus inherited English, German and Spanish support | Italian |
| [Space and clicks](docs/INSTALL.md#space-and-clicks-on-windows) | Tab stays available for navigation | Native bar with clickable suggestions |
| Activation | Optional start at sign-in | Switch to OpenCorrect from the input menu |

**Personal memory** is optional and initially off. After two immediate Esc reversals of the same replacement it stays click-only. Two repeated choices can promote an existing suggestion. After three uses of a punctuation mark following a known word, the bar may offer the mark on the right. Choosing it is optional. Preferences are stored on each device separately. [Storage, reset and privacy](SECURITY.md#personal-memory).

**Windows learning.** Enable the optional **Learn words and sequences** switch. In Italian, a frequent continuation can enter the bar even if the base model never proposed it. The last two words and recent use influence suggestions. Windows encrypts the additional local profile. [Setup and example](docs/INSTALL.md#memory).

**Windows interface.** The notification area, settings and feedback support Italian independently of writing languages. The tricolor icon turns gray when paused. [Tray guide](docs/INSTALL.md#windows-interface).

## Try the preview

For the packaged app, follow the [installation and troubleshooting guide](docs/INSTALL.md). To build from source, clone the release with `git clone --branch v2.0.0-preview.3 https://github.com/gabrielepetteno/OpenCorrect.git` and open the OpenCorrect directory.

**Windows** requires PowerShell 7, Visual Studio with Desktop development with C++, CMake and Ninja. The isolated WPF editor also needs the .NET 10 SDK.

```powershell
pwsh -NoProfile -File scripts/build.ps1 -Config Release
dotnet build src/panel/OpenCorrect.csproj -c Release -o build/panel
.\build\panel\OpenCorrect.Settings.exe --white-preview
```

This developer editor keeps its settings separate from the installed service. [Panel checks](src/panel/README.md).

**Mac** builds on Apple silicon with Xcode 27 and its command line tools. Run `bash macos/build.sh` from the repository root. The script runs tests and writes the ZIP to `dist/`. It leaves your active input source unchanged. [Mac integration notes in Italian](macos/README.md).

## Project and attribution

[Gabriele Pettenò](https://github.com/gabrielepetteno) maintains OpenCorrect as an independent fork of [TapCorrect](https://github.com/tapcorrect/TapCorrect) by Arthur Engelmann. The [upstream baseline](https://github.com/tapcorrect/TapCorrect/tree/fb3277f8fa787df167601b1d09c5275247de1d47) provides the Windows text service, core engine, tray and original language support. This fork adds Italian prediction, personal preferences and the Mac input method.

[Windows comparison](docs/COMPARISON.md) · [Contributing and build checks](CONTRIBUTING.md) · [Security](SECURITY.md) · [GPL-3.0 code](LICENSE) · [Data licenses and attribution](THIRD_PARTY_NOTICES.md)

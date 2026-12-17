# Install OpenCorrect 2.0

[Italiano](INSTALL.it.md) · [Mac Preview 2](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.2) · [Windows Preview 3](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.3) · [Features](../README.md)

Choose **one** package for the computer you use. GitHub’s automatically generated source archives are for developers. The Windows installer and Mac ZIP already contain the Italian model.

## Verification

Use Preview 3 for Windows and Preview 2 for Mac. Download `SHA256SUMS.txt` from the same release. From the directory containing both files, run the command for your platform.

Windows PowerShell

```powershell
(Get-FileHash .\OpenCorrect-2.0.0-preview.3-Windows-x64-Setup.exe -Algorithm SHA256).Hash
Get-Content .\SHA256SUMS.txt
```

Mac Terminal

```bash
shasum -a 256 OpenCorrect-2.0.0-preview.2-macOS-arm64.zip
cat SHA256SUMS.txt
```

Compare all 64 hexadecimal characters with the line for your filename, ignoring letter case. Stop if they differ. Matching hashes verify the bytes against the manifest. They do not authenticate a publisher.

## Windows

**Local Preview 4** — To upgrade from Preview 3, run the new Preview 4 installer directly. It preserves settings and learned data in the Windows profile. Reopen editors to load the updated text service.

**Published Preview 3**

1. Use Windows 10 or 11 x64. The installer is unsigned and requests administrator approval. Check that you trust the source before opening it.
2. **Existing installation** — Setup stops if the `CorrettoreItaliano` installation folder already exists. If you want to keep your current setup, stop here. To replace it, save work, close editors, exit the tray app and uninstall the previous version via Settings → Apps. Restart if Windows asks. If the folder remains, stop and report it. Avoid manual DLL replacement or registration.
3. Run the new installer. Launch **OpenCorrect (sperimentale)** from Start. Open settings from the notification area. Turn on **Enabled**, **Show the bar** and **Completa con Spazio**. Select **Italiano**. For a first test, disable automatic language switching. **Start with Windows** is optional.
4. Reopen the target editor. The text service loads into individual applications. Processes that were already running may retain an older service until fully closed.

To pause, switch off **Enabled**. To remove the app, exit OpenCorrect, close editors and uninstall through Windows Settings. For rollback, use the [previous release](https://github.com/gabrielepetteno/OpenCorrect/releases/tag/v2.0.0-preview.2) after a clean uninstall. Keep any personal vocabulary private.

### Windows interface

The tray, notifications and settings support Italian as a Windows display language. Writing languages remain independent. The tricolor icon turns gray when correction is disabled. To change it, toggle automatic correction or use the shortcut shown in the menu.

## macOS

1. Use macOS 27 on Apple silicon. The ZIP contains a native input method with an ad hoc signature. It has no Developer ID signature or Apple notarization. If macOS blocks it, leave protections enabled. You can [build from source](../README.md#try-the-preview) with Xcode 27 on a Mac.
2. Extract **OpenCorrect.app**. In Finder press **Shift–Command–G**, enter `~/Library/Input Methods/` and move the app there. Create the folder in your user Library if missing. If replacing a test copy, switch back to your usual keyboard first and keep the old app outside this folder.
3. Save your work, sign out and back in. In System Settings → Keyboard → Text Input → Edit, choose **+** and add **OpenCorrect Italiano**. Keep your regular keyboard available.
4. Select OpenCorrect in the input menu. Open **Impostazioni OpenCorrect…** from that menu. Enable correction, the bar and completion with Space. A standalone window is not expected when you double-click the app.

To pause, select your usual input source. To uninstall, switch away, remove OpenCorrect from the input list, move only its app out of Input Methods and sign out and back in. To roll back, restore your previous copy before signing back in.

## First test

In a new document in Notepad or TextEdit, temporarily disable the editor’s own autocorrection to isolate the test. Type `voglio anch` by hand. Press **Space** with **anche** highlighted. Try **Esc** immediately afterward. Repeat and use a period instead. Then type `Buona ` and click **giornata**. Restore your editor’s settings afterward.

### Space and clicks on Windows

In **Settings → General**, turn on **Show the bar** and **Completa con Spazio**.

- Type `anch` and press **Space** when **anche** is the active middle suggestion to complete it with one trailing space.
- In WPF editors, OpenCorrect requests plain Space for a visible active middle suggestion. Type `voglio anch` and press Space to check that `voglio anche` has exactly one trailing space.
- After `Buona `, click a suggestion to insert the next word or keep typing.
- **Tab**, **Shift+Tab** and **Ctrl+Tab** stay with the app even with the bar visible. Old Tab assignments are ignored. No need to press Esc before moving between fields.

## Memory

Choose **General → Personal memory** on Windows or **Impostazioni OpenCorrect… → Memoria personale** on Mac. This setting starts off on fresh profiles. Disabling it preserves the counters. Use **Reset personal memory** or **Azzera memoria…** to clear them before removing the app. Windows learned words are managed separately. [Privacy details](../SECURITY.md#personal-memory).

### Learn words and sequences on Windows

Under **General**, enable **Personal memory**, **Completa con Spazio** and **Learn words and sequences**. Show the bar and choose Italian. The new switch defaults to off even for existing memory users.

Manually type `Buona riunione oggi` on three separate lines in Notepad without accepting suggestions. The first letter of `oggi` confirms `riunione`. Wait a few seconds, then type `Buona ` on a new line. Look for **riunione** in the bar. Explicit choices can take priority. Click a next word to insert it.

Only dictionary entries qualify. Personal completions start at three letters. Continuations use one or two preceding words. Scores halve every 30 days without reinforcement. Hosts that omit keystroke or edit events may prevent learning. Disabling preserves counts. **Reset personal memory** also clears this profile and leaves the separate learned dictionary intact.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| The bar never appears | Check the active language, bar and completion settings. Reopen the app or switch to the correct input source. Try a simple text editor first. |
| The Mac source is missing | Check the unzipped app location, then sign out and back in. Verify the chip type and macOS version. |
| Corrections appear twice | Check the editor’s built-in correction and other typing assistants. Test one at a time. |
| Space leaves a word untouched | Space accepts an active center suggestion. Passive and next-word proposals require a click. |
| Only one app is affected | Some fields restrict reading or replacing text. Use your normal keyboard for unsupported fields. |

[Report a problem](https://github.com/gabrielepetteno/OpenCorrect/issues/new) with OS version, editor, keyboard layout, release, exact keys and a made-up example. Keep passwords, logs and personal text out of public issues.

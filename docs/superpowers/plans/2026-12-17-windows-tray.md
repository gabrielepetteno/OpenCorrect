# Italian tray and OpenCorrect icon

- Check Italian, German and English language labels in tests/prediction_tests.cpp and the Windows ICO format in tests/test_tray.py.
- Cover the full Windows settings UI, sort controls, key names, confirmation dialogs and validation errors in Italian.
- Localize the tray menu, tooltip, app list, on-screen confirmations and paused state in src/tray. Use the existing Windows UI language and keep the writing language independent.
- Package the supplied PNG in multiple sizes with the local icon_gen utility. Embed active and paused icons, share the active icon with Settings.
- Run the Release suite and inspect the deployed menu and icons. Update only the tray in Program Files with a rollback copy, preserving the engine and preferences. No publishing.

## Verification

The Release build passed 1,135 tests on Italian Windows. The installer check, test_tray.py, test_context.py, test_release.py, mac_bundle.py and git diff --check passed. Semgrep exceeded the local timeout. The narrower text search for shell system calls found none.

All seven available settings pages were inspected with sample words. The screenshot helper now prints each visible control directly, avoiding stale tiles from other pages. After installation, the native popup exposed Italian names for six standard commands and the settings class loaded both icon sizes. The installed tray executable matched the new build and the text service hash stayed unchanged. The previous executable is preserved with the suffix .pre-italiano.

To repackage this logo from the repository root, build the icon_gen target and run the following command.

```powershell
.\build\bin\icon_gen.exe resources\icons\OpenCorrect.png resources\icons\PredictiveInput.ico resources\icons\OpenCorrectPaused.ico build\opencorrect-tray-preview.png
```

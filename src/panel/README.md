# OpenCorrect settings and typing preview

The WPF panel is optional and separate from the native tray. Build the [native project first](../../README.md#try-the-preview). The .NET project copies the CMake-built GlassEngine.dll and dictionary resources into its output directory.

- `--white-preview` opens an isolated preview. Changes stay in the window.
- Without that flag, appearance settings and Windows sign-in startup can control an installed fork. Other sections are examples. The panel retains the internal CorrettoreItaliano paths for compatibility with earlier builds.
- `--general` opens General. The startup switch targets the tray executable under Program Files.
- `--check` exercises the pages, theme rendering and example text box. It writes theme images and a result file to the current directory. Run it from the build directory.

```powershell
Push-Location build/panel
dotnet OpenCorrect.Settings.dll --check --white-preview
Get-Content esito.txt
Pop-Location
```

Developer-only checks `--live-test` and `--check-startup` combined with `--check` modify real user settings. The startup check ends with startup enabled. Use a disposable test profile.

[Bridge.cpp](Bridge.cpp) calls the same prediction library as the native service. [Engine.cs](Engine.cs) handles the UTF-16 boundary. [Start.cs](Start.cs) draws the UI and implements the sample editor. Italian context rules including “splendida giornata” and the punctuation mask come from the native engine. The bundled model is copied from `resources/dictionaries` at build time. Persistent personal memory is controlled from the native tray and is separate from this editor. Set `OC_REQUIRE_CONTEXT=1` during checks to require it. The preview keeps separate controls for completion and next-word suggestions, while the tray uses a single mobile option. An editor check does not exercise the TSF service inside another process.

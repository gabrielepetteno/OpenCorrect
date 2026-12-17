# OpenCorrect 2.0 Implementation Plan

**Goal** Improve Italian writing quality on Windows with measurable offline tests.

**Architecture** Keep a single native C++ decision path for the service and its audits. Use a bounded optional Italian phrase index, generated offline. Keep typing offline and the development editor isolated from the installed service.

**Tech stack** MSVC, CMake, PowerShell 7, Python 3 for corpus preparation, WPF on .NET 10.

## Baseline and acceptance

- [x] Build da831f9 with `pwsh -NoProfile -File scripts/build.ps1 -Config Release -Target prediction_tests`. 1058 checks pass. Four-language detection changes 813/6192 tokens starting in English, 6 in Italian. Synthetic typos recovered 3298/3382.
- [x] In tests/prediction_tests.cpp add typed Italian switch, paste, excluded language, valid forms, and next-word cases. Check failures with the same command.
- [x] In src/prediction/language_detector.cpp and src/tip/text_service.cpp use recent evidence for Italian, make cross-language suggestions passive when needed and reset history on actual focus changes. Replay `prediction_tests --detect it sample.txt en` with PI_DETECT_LANGUAGES=en,de,es,it. Target fewer than 1% changed tokens and preserve the Italian typo score.
- [x] In src/prediction/suggestion_engine.cpp share context with src/panel/Bridge.cpp and remove the WPF-only override in Start.cs. Check the same adjective and prefix in both modes.
- [x] Build optional Italian next-word statistics with tools/dictionaries/build_context.py. Keep the training corpus outside the repository and the evaluation sample in the ignored build directory. Compare next-word hits on an excluded set using `prediction_tests --next it sample.txt`. Reject malformed data, use the built-in choices without a model.
- [x] Build Release and run tests/check_fork_installer.ps1, dotnet build src/panel/OpenCorrect.csproj -c Release -o build/panel and dotnet OpenCorrect.Settings.dll --check in build/panel. Check distribution without registering a service.
- [x] Document measurements, remaining host and installation checks, and inspect git diff --check and git status. The original plan ended with the local preview.

## Approved follow-up for 2.0 Preview

- [x] Add regression checks in tests/prediction_tests.cpp for bounded preferences, Esc, punctuation, storage and reset.
- [x] Connect src/common/typing_memory to successful Italian TSF edits and native General controls. Persist only bounded counters on this PC. Disable by default for new installs.
- [x] Run Release tests, panel and installer checks. Use the reviewed public corpus index only.

### Release procedure

Back up the current installation, activate the verified build and check the tray and files. Publish approved sources and free preview assets on the personal fork.

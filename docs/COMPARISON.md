# How OpenCorrect fits alongside other Windows typing assistants

[OpenCorrect](../README.md) is a fork of [TapCorrect](https://github.com/tapcorrect/TapCorrect). This comparison describes the projects' published features and our implementation. It is not a benchmark of accuracy, speed or app compatibility.

| Project | Documented approach | When OpenCorrect may fit better |
| --- | --- | --- |
| [TapCorrect](https://github.com/tapcorrect/TapCorrect/tree/fb3277f8fa787df167601b1d09c5275247de1d47) | Our upstream baseline provides offline correction and a three-candidate bar for English, German and Spanish. | You write in Italian and want Italian word-form protection, next-word suggestions and Esc to undo. |
| [WinCorrect](https://github.com/Attaro03/WinCorrect#readme) | German-first Windows correction designed for silent operation without a suggestion popup. | You prefer to see alternatives near the caret and choose a completion. |
| [TypeAssist](https://github.com/mkovich/TypeAssist#readme) | Offline Windows autocorrect and prediction for Persian and English, including a suggestion bar. | You want Italian completion with word ranking based on curated Italian phrases and session frequency. |
| [AutoCorrect for Windows](https://github.com/DavidOfMA/Autocorrect-for-Windows#readme) | AutoHotkey v2 script with common typo replacements. | You want frequency-ranked dictionary suggestions, including endings of unfinished words. |

## Where to inspect the differences

- [Italian dictionary build](../tools/dictionaries/build_it_IT.ps1) and [data credits](../THIRD_PARTY_NOTICES.md)
- [Bundled offline next-word index](../src/prediction/italian_context.cpp) and [local trainer](../tools/dictionaries/build_context.py)
- [Ranking and next-word rules](../src/prediction/suggestion_engine.cpp) and [regression cases](../tests/prediction_tests.cpp)
- [Caret edits and key handling](../src/tip/text_service.cpp)
- [Mac input method](../macos/README.md) and [AppKit integration tests](../tests/mac_client.mm)
- [Windows suggestion bar](../src/ui/candidate_window.cpp) and [experimental settings](../src/panel/README.md)

Offline operation and the original suggestion bar are inherited strengths. OpenCorrect's Italian rules are experimental. See [the audit](ITALIAN-PROTOTYPE.md) before evaluating it for everyday use.

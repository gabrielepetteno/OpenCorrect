# Contributing to OpenCorrect

Issue reports and pull requests in English or Italian are welcome. Send fork-specific changes to [OpenCorrect](https://github.com/gabrielepetteno/OpenCorrect), maintained independently of [TapCorrect](https://github.com/tapcorrect/TapCorrect).

## Report a correction

Use invented text. Include the language, keyboard layout, application, typed characters, key pressed, actual text and expected text. Mention whether completion on Space was enabled. For example, “Italian, Notepad, immobilizzo + Space, expected immobilizzo, got immobilizza.”

## Test a change

1. Follow the [build guide](README.md#try-the-preview). The Release build runs the native tests.
2. Add a regression case in [prediction_tests.cpp](tests/prediction_tests.cpp) for new prediction behavior. Include a nearby valid word that must stay unchanged.
3. For panel changes run [the panel checks](src/panel/README.md). For text service changes document which hosts you tested in an isolated Windows environment. Do not register DLLs from a writable checkout.
4. Describe any new dictionary sources and licensing in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Do not submit personal writing samples, logs or credentials.

The code is distributed under [GPL-3.0](LICENSE). The original project's contribution instructions are available [upstream](https://github.com/tapcorrect/TapCorrect/blob/main/CONTRIBUTING.md).

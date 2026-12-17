# Contributing to OpenCorrect

Issue reports and pull requests in English or Italian are welcome. Send fork-specific changes to [OpenCorrect](https://github.com/gabrielepetteno/OpenCorrect), maintained independently of [TapCorrect](https://github.com/tapcorrect/TapCorrect).

## Report a correction

Use invented text. Include the operating system version, OpenCorrect build, language, keyboard layout, application, typed characters, key pressed, actual text and expected text. Mention whether completion on Space was enabled. For example, “Italian, Notepad, immobilizzo + Space, expected immobilizzo, got immobilizza.”

## Test a change

1. Follow the [build guide](README.md#try-the-preview). The Release build runs the native tests.
2. Add a regression case in [prediction_tests.cpp](tests/prediction_tests.cpp) for new prediction behavior. Include a nearby valid word that must stay unchanged.
3. For panel changes run [the panel checks](src/panel/README.md). For text service changes document which hosts you tested in an isolated Windows environment. Do not register DLLs from a writable checkout.
4. Describe any new dictionary sources and licensing in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Do not submit personal writing samples, logs or credentials.

## Cross-platform checks

- Run `python -B tests/test_release.py` from the root to check version metadata, download links and documentation. Run `python -B tests/test_context.py` for the public model fixture.
- On Windows, set `$env:OC_REQUIRE_CONTEXT='1'`, run the Release build and `pwsh -NoProfile -File tests/check_fork_installer.ps1`. Build the installer with Inno Setup 6 using `ISCC.exe packaging/CorrettoreItaliano.iss`. Use a clean checkout with only tracked dictionary resources.
- On Apple silicon, run `bash macos/build.sh` with Xcode 27. Add session cases in [mac_session.cpp](tests/mac_session.cpp) and editor checks in [mac_client.mm](tests/mac_client.mm). Registration is checked on a disposable runner. [Live typing checklist](macos/README.md).
- For shared changes, check [Windows](.github/workflows/build.yml) and [macOS](.github/workflows/macos.yml) against the same commit. Both jobs build artifacts without publishing a release. Keep all personal test data out of the package.
- For a preview, download the two packages from successful runs on the tagged commit, verify the artifact checksums and generate one `SHA256SUMS.txt` for the EXE and ZIP. Publish those three files together. Re-download anonymously and compare the public bytes before announcing the release.

The code is distributed under [GPL-3.0](LICENSE). The original project's contribution instructions are available [upstream](https://github.com/tapcorrect/TapCorrect/blob/main/CONTRIBUTING.md).

# Windows personal suggestions

**Goal** Learn repeated Italian words and continuations typed by hand on Windows, offline.

**Architecture** Feed the existing TSF word boundary events into a bounded local model. Use dictionary IDs and fingerprints, keep history per focused editor and protect persistence with user-scoped Windows DPAPI. Share only aggregate counts across local processes. Keep the public model immutable.

**Tech stack** C++23, Windows TSF, Win32 registry, Crypt32, existing background writer.

- [x] Add failing tests in tests/prediction_tests.cpp for a new continuation, two-word context, completion, confirmation, decay, invalid input and reset.
- [x] Implement the bounded model under src/common, integrate it in src/tip and retain explicit Esc and click preferences.
- [x] Add a separate opt-in control to src/tray. Verify Windows-only persistence and delayed write invalidation on a disposable volatile key.
- [x] Build Release, run the regression suite and benchmark full capacity. Document limitations. No activation or publishing.

## Local verification

On Windows x64, `scripts/build.ps1 -Config Release` with `OC_REQUIRE_CONTEXT=1` passed 1,125 checks. A 3,000-iteration synthetic benchmark at 1,024 entries measured 8.7 µs median and 14.3 µs p95 for one personal completion lookup plus one next-word lookup. Model size was 24,584 bytes. These figures exclude the base predictor, registry, encryption, TSF and rendering. The disposable registry test exercised a DPAPI round trip, opt-out, stale writes, corruption and reset.

Installer checks and the Python context, release and Mac bundle contract tests passed. No installation, live editor test, Mac build, commit or release. See [the manual Windows test](../../INSTALL.it.md#memoria) for the next verification.

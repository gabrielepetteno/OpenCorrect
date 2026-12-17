# OpenCorrect security

OpenCorrect is an experimental independent fork of [TapCorrect](https://github.com/tapcorrect/TapCorrect). There is no supported stable release or automatic update channel for this fork.

The Windows text service runs inside host processes and can access text in supported fields. Use synthetic input for testing. Keep diagnostics and typed-text logging off. Never register the service DLL from a user-writable build folder.

Please use [private vulnerability reporting](https://github.com/gabrielepetteno/OpenCorrect/security/advisories/new) if available. Otherwise, contact [the maintainer](https://github.com/gabrielepetteno) to arrange a private channel. Never post credentials, private text, crash dumps or exploit details in public issues.

Report problems in the original project to [TapCorrect](https://github.com/tapcorrect/TapCorrect/security/policy).

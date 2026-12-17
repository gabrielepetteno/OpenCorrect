# OpenCorrect Preview 4 Windows upgrade

Base 31a3c27 plus local Preview 4 changes. Retain the four existing Windows plans and builds. Deliver a local in-place upgrade with the same AppId and stable COM path.

1. Exercise tests/check_fork_installer.ps1 before and after the change. Verify the fixed directory, owner product, version, reparse-point guards, profile isolation, tray shutdown and rollback.
2. Update packaging/CorrettoreItaliano.iss. Preserve the previous binaries in a protected sibling directory within the installation. Keep the existing registration and append the uninstall log.
3. Compile a separate non-admin fixture, test rejection, locked-file rollback and successful replacement. Verify the package, local settings and learned data before and after updating.
4. Update docs/PREVIEW4.it.md, installation guides and checksums. No publishing or forced restarts.

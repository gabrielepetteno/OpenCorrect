# Windows navigation and suggestion acceptance

Base d833574 on main. Keep the three existing local plans and the release draft private until checks complete. No new shortcut or keyboard monitor.

1. Exercise Tab and modified Tab in tests/prediction_tests.cpp, including saved shortcuts. Verify failure before reserving Tab in src/common/shortcuts.cpp. Retain the current/next selection tests for mouse clicks.
2. Remove Tab acceptance from src/tip/text_service and src/common/language_state. Clear stale suggestions on navigation. Remove the obsolete setting in src/tray/settings_window.cpp.
3. Update both guides and READMEs. Run the Release build, installer isolation, icon, model, metadata and Mac checks. Preserve the existing binaries before installing and verify both installed hashes and enabled Space completion.
4. Check the WPF-specific routing for plain Space on an active middle suggestion. Test the installed WPF and RichEdit editors with identical phrases.
The installed service passed the WPF and RichEdit checks for completion, accent, Tab navigation and next-word click. Both editors verified exactly one trailing space.

5. Commit and push only approved files. Rebuild both packages on GitHub Actions. Publish a matching draft with checksums only after both jobs pass.

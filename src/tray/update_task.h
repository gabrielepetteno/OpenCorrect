#pragma once

#include <string>

// The scheduled task that installs updates: registered by the installer,
// it runs this program from Program Files as the local system account
// ("--install-update", Updater::InstallAsSystem), so an update needs no
// administrator prompt. It has no schedule of its own; the tray starts it
// when its check finds a newer signed version, and signed-in users may only
// start it, not change it. The task takes no input from whoever starts it:
// it reads the manifest itself and checks everything again.
namespace UpdateTask
{
    // Registers (or replaces) the task for the program at exePath. Needs
    // administrator rights; the installer calls it.
    bool Register(const std::wstring &exePath);
    // Removes it (the uninstaller). True if it's gone.
    bool Unregister();
    // Starts it, as any signed-in user may. False if it isn't registered
    // or couldn't be started.
    bool Start();
    // Whether it exists and runs this program (for --check-update and the
    // sandbox test).
    std::wstring Describe();
}

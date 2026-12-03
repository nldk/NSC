#ifndef NSC_FILE_DIALOG_H
#define NSC_FILE_DIALOG_H

#include <optional>
#include <string>

// The system's own open / save file dialogs (nativefiledialog-extended). On Linux this goes through
// xdg-desktop-portal, so you get the desktop's dialog (KDE, GNOME, ...). The calls block until the
// dialog is closed, and the dialog is attached to NRE's window.
namespace FileDialog {
    // Call after NRE::init() (needs the window).
    void init();
    // Call before NRE::shutdown().
    void shutdown();

    // filterName is what the dialog shows ("NSC scene"), extensions is a comma-separated list without dots ("nsc").
    // startDir may be empty. Returns the chosen path, or nothing when the dialog is cancelled or fails.
    std::optional<std::string> openFile(const char* filterName, const char* extensions, const std::string& startDir);
    // Like openFile; defaultName is the file name filled in (may be empty).
    std::optional<std::string> saveFile(const char* filterName, const char* extensions, const std::string& startDir,
                                        const std::string& defaultName);
    // Picks a folder. startDir may be empty. Returns the chosen folder, or nothing when cancelled or failed.
    std::optional<std::string> pickFolder(const std::string& startDir);
}

#endif //NSC_FILE_DIALOG_H

#include "file_dialog.h"

#include "renderer.h"
#include "renderer_unsafe.h"   // NRE::Unsafe::getWindow, to attach the dialog to our window

#include <iostream>

// Which native handles nfd_glfw3.h can get from the GLFW window.
#if defined(_WIN32)
#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(__linux__)
#define GLFW_EXPOSE_NATIVE_X11
#define GLFW_EXPOSE_NATIVE_WAYLAND
#endif
#include <nfd_glfw3.h>

namespace {
    bool ready = false;   // NFD_Init succeeded

    nfdwindowhandle_t parentWindow() {
        nfdwindowhandle_t handle{};   // stays "no parent" if the window type isn't supported
        (void)NFD_GetNativeWindowFromGLFWWindow(NRE::Unsafe::getWindow(), &handle);
        return handle;
    }

    std::optional<std::string> result(nfdresult_t r, nfdu8char_t* path) {
        if (r == NFD_OKAY) {
            std::string chosen = path;
            NFD_FreePathU8(path);
            return chosen;
        }
        if (r == NFD_ERROR) std::cerr << "File dialog: " << NFD_GetError() << '\n';
        return std::nullopt;   // NFD_CANCEL: the user closed it
    }
}

namespace FileDialog {
    void init() {
        if (NFD_Init() != NFD_OKAY) {
            std::cerr << "File dialog: " << NFD_GetError() << '\n';
            return;
        }
        ready = true;
        // On Wayland the dialog can only be attached to our window if NFD uses GLFW's Wayland connection.
        (void)NFD_SetDisplayPropertiesFromGLFW();
    }

    void shutdown() {
        if (ready) NFD_Quit();
        ready = false;
    }

    std::optional<std::string> openFile(const char* filterName, const char* extensions, const std::string& startDir) {
        if (!ready) return std::nullopt;
        nfdu8filteritem_t filter{filterName, extensions};
        nfdopendialogu8args_t args{};
        args.filterList = &filter;
        args.filterCount = 1;
        args.defaultPath = startDir.empty() ? nullptr : startDir.c_str();
        args.parentWindow = parentWindow();
        nfdu8char_t* path = nullptr;
        // Called before result(), not as its argument: argument order is unspecified, and GCC reads
        // path (still null) before the dialog has filled it in.
        nfdresult_t r = NFD_OpenDialogU8_With(&path, &args);
        return result(r, path);
    }

    std::optional<std::string> saveFile(const char* filterName, const char* extensions, const std::string& startDir,
                                        const std::string& defaultName) {
        if (!ready) return std::nullopt;
        nfdu8filteritem_t filter{filterName, extensions};
        nfdsavedialogu8args_t args{};
        args.filterList = &filter;
        args.filterCount = 1;
        args.defaultPath = startDir.empty() ? nullptr : startDir.c_str();
        args.defaultName = defaultName.empty() ? nullptr : defaultName.c_str();
        args.parentWindow = parentWindow();
        nfdu8char_t* path = nullptr;
        nfdresult_t r = NFD_SaveDialogU8_With(&path, &args);
        return result(r, path);
    }

    std::optional<std::string> pickFolder(const std::string& startDir) {
        if (!ready) return std::nullopt;
        nfdpickfolderu8args_t args{};
        args.defaultPath = startDir.empty() ? nullptr : startDir.c_str();
        args.parentWindow = parentWindow();
        nfdu8char_t* path = nullptr;
        nfdresult_t r = NFD_PickFolderU8_With(&path, &args);
        return result(r, path);
    }
}

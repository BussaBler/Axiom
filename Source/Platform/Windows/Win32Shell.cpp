#include "axpch.h"
#include <basetsd.h>
#include <cstddef>
#include <Windows.h>
#include "Utils/PlatformShell.h"

namespace Axiom {
    bool PlatformShell::openWithDefaultApp(const std::filesystem::path &filePath) {
        HINSTANCE app = ShellExecuteW(NULL, L"open", filePath.c_str(), NULL, NULL, 0);
        return  reinterpret_cast<INT_PTR>(app) > 32;
    }

    bool PlatformShell::revealInFileExplorer(const std::filesystem::path &filePath) {
        return false;
    }

    bool PlatformShell::openURL(const std::string &url) {
        return false;
    }
}

#include "axpch.h"

#include "Utils/PlatformPaths.h"

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace Axiom {
    std::filesystem::path PlatformPaths::executablePath() {
        std::error_code error;
        std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe", error);
        return error ? std::filesystem::path() : path;
    }

    std::filesystem::path PlatformPaths::resourceDirectory() {
        return executablePath().parent_path();
    }

    std::filesystem::path PlatformPaths::userDataDirectory(const std::string& applicationName) {
        if (const char* dataHome = std::getenv("XDG_DATA_HOME"); dataHome && *dataHome) {
            return std::filesystem::path(dataHome) / applicationName;
        }
        const char* home = std::getenv("HOME");
        return std::filesystem::path(home ? home : ".") / ".local" / "share" / applicationName;
    }
} // namespace Axiom

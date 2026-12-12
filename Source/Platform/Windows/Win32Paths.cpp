#include "axpch.h"

#include "Utils/PlatformPaths.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <shlobj.h>

#include <cstdlib>
#include <filesystem>
#include <string>

namespace Axiom {
    std::filesystem::path PlatformPaths::executablePath() {
        std::wstring buffer(MAX_PATH, L'\0');
        while (true) {
            const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
            if (length == 0) {
                return {};
            }
            if (length < buffer.size()) {
                buffer.resize(length);
                return std::filesystem::path(buffer);
            }
            buffer.resize(buffer.size() * 2);
        }
    }

    std::filesystem::path PlatformPaths::resourceDirectory() {
        return executablePath().parent_path();
    }

    std::filesystem::path PlatformPaths::userDataDirectory(const std::string& applicationName) {
        PWSTR folder = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &folder))) {
            std::filesystem::path result(folder);
            CoTaskMemFree(folder);
            return result / applicationName;
        }
        CoTaskMemFree(folder);

        const char* appData = std::getenv("APPDATA");
        return std::filesystem::path(appData ? appData : ".") / applicationName;
    }
} // namespace Axiom

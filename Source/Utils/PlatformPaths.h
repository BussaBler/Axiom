#pragma once

#include <filesystem>
#include <string>

namespace Axiom {
    class PlatformPaths {
      public:
        static std::filesystem::path executablePath();
        static std::filesystem::path resourceDirectory();
        static std::filesystem::path userDataDirectory(const std::string& applicationName);
    };
} // namespace Axiom

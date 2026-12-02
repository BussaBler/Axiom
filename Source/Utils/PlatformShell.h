#pragma once

#include <filesystem>
namespace Axiom {
    class PlatformShell {
      public:
        static bool openWithDefaultApp(const std::filesystem::path& filePath);
        static bool revealInFileExplorer(const std::filesystem::path& filePath);
        static bool openURL(const std::string& url);
    };
} // namespace Axiom

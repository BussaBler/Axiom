#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Axiom {
    struct FileInfo {
        std::string name;
        std::string extension;
        bool isDirectory;
        uint64_t size;
    };

    class FileSystem {
      public:
        static void mount(const std::string& virtualPrefix, const std::filesystem::path& physicalPath);
        static std::filesystem::path resolvePath(std::string_view virtualPath);

        static bool exists(std::string_view virtualPath);
        static std::vector<uint8_t> readFile(std::string_view virtualPath);
        static std::string readFileStr(std::string_view virtualPath);
        static void writeFile(std::string_view virtualPath, std::vector<uint8_t>& data);
        static void writeFile(std::string_view virtualPath, const std::string& data) {
            std::vector<uint8_t> bytes(data.begin(), data.end());
            writeFile(virtualPath, bytes);
        }
        static std::vector<FileInfo> getDirectory(std::string_view virtualPath);
        static void createDirectory(std::string_view virtualPath);
        static void setWorkingDirectory(std::string_view virtualPath);
        static const std::filesystem::path& getWorkingDirectory() { return workingDirectory; }

      private:
        static std::filesystem::path workingDirectory;
        static std::unordered_map<std::string, std::filesystem::path> mounts;

        inline static constexpr std::string ENGINE_VIRTUAL_PATH = "axiom://";
    };
} // namespace Axiom

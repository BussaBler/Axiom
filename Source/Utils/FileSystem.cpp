#include "axpch.h"

#include "FileSystem.h"

#include "Core/Log.h"

namespace Axiom {
    std::filesystem::path FileSystem::workingDirectory = std::filesystem::current_path();
    std::unordered_map<std::string, std::filesystem::path> FileSystem::mounts;

    void FileSystem::mount(const std::string& virtualPrefix, const std::filesystem::path& physicalPath) {
        mounts[virtualPrefix] = physicalPath;
        AX_CORE_LOG_INFO("Mounted VFS: {} to {}", virtualPrefix, physicalPath.generic_string());
    }

    std::filesystem::path FileSystem::resolvePath(std::string_view virtualPath) {
        size_t schemePos = virtualPath.find("://");

        if (schemePos != std::string::npos) {
            std::string prefix(virtualPath.substr(0, schemePos + 3));
            auto it = mounts.find(prefix);
            if (it != mounts.end()) {
                std::string_view suffix = virtualPath.substr(schemePos + 3);
                return it->second / suffix;
            }
        }

        return virtualPath;
    }

    bool FileSystem::exists(std::string_view virtualPath) {
        return std::filesystem::exists(resolvePath(virtualPath));
    }

    std::vector<uint8_t> FileSystem::readFile(std::string_view virtualPath) {
        std::filesystem::path resolvedPath = resolvePath(virtualPath);
        std::ifstream in{resolvedPath, std::ios::binary};
        if (!in) {
            AX_CORE_LOG_ERROR("Could not open the file: {0}", resolvedPath.generic_string());
            return {};
        }

        std::vector<uint8_t> buf(std::istreambuf_iterator<char>(in), {});
        return buf;
    }

    std::string FileSystem::readFileStr(std::string_view virtualPath) {
        std::filesystem::path resolvedPath = resolvePath(virtualPath);
        std::ifstream in{resolvedPath, std::ios::in | std::ios::binary | std::ios::ate};
        if (!in) {
            AX_CORE_LOG_ERROR("Could not open the file: {0}", resolvedPath.generic_string());
            return {};
        }

        const auto size = in.tellg();
        std::string buf(size, '\0');
        in.seekg(0, std::ios::beg);
        in.read(buf.data(), size);
        in.close();
        return buf;
    }

    void FileSystem::writeFile(std::string_view virtualPath, std::vector<uint8_t>& data) {
        std::filesystem::path resolvedPath = resolvePath(virtualPath);
        std::ofstream out{resolvedPath, std::ios::binary | std::ios::trunc};
        if (!out) {
            AX_CORE_LOG_ERROR("Could not write the file: {0}", resolvedPath.generic_string());
        }
        out.write(reinterpret_cast<const char*>(data.data()), data.size());
        out.close();
    }

    std::vector<FileInfo> FileSystem::getDirectory(std::string_view virtualPath) {
        std::filesystem::path resolvedPath = resolvePath(virtualPath);
        std::vector<FileInfo> files{};

        if (!exists(virtualPath)) {
            AX_CORE_LOG_WARN("Could not get the directory: {0}", resolvedPath.generic_string());
            return files;
        }

        for (const auto& entry : std::filesystem::directory_iterator(resolvedPath)) {
            FileInfo fileInfo = {.name = entry.path().filename().string(),
                                 .extension = entry.path().extension().string(),
                                 .isDirectory = entry.is_directory(),
                                 .size = entry.is_directory() ? 0 : entry.file_size()};
            files.push_back(fileInfo);
        }
        return files;
    }

    void FileSystem::createDirectory(std::string_view virtualPath) {
        std::filesystem::create_directory(resolvePath(virtualPath));
    }

    void FileSystem::setWorkingDirectory(std::string_view virtualPath) {
        std::filesystem::path resolvedPath = resolvePath(virtualPath);
        if (std::filesystem::exists(resolvedPath) && std::filesystem::is_directory(resolvedPath)) {
            workingDirectory = std::filesystem::absolute(resolvedPath);
            std::filesystem::current_path(workingDirectory);
        } else {
            AX_CORE_LOG_ERROR("The specified path does not exist or is not a directory: {}", resolvedPath.generic_string());
        }
    }
} // namespace Axiom

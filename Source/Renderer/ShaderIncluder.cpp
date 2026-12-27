#include "ShaderIncluder.h"

#include "Utils/FileSystem.h"
#include "shaderc/shaderc.h"

#include <filesystem>
#include <format>
#include <string>

namespace Axiom {
    shaderc_include_result* ShaderIncluder::GetInclude(const char* requestedSource, shaderc_include_type type, const char* requestingSource,
                                                       size_t includeDepth) {
        std::filesystem::path fullPath = includeDir / std::string(requestedSource);

        IncludeData* includeData = new IncludeData();
        includeData->sourceName = fullPath.generic_string();
        includeData->content = FileSystem::readFileStr(fullPath.generic_string());

        if (includeData->content.empty()) {
            std::string errorMsg = std::format("Failed to read include file {} in shader {}", requestedSource, requestingSource);
            shaderc_include_result* failedResult = new shaderc_include_result();
            failedResult->source_name = 0;
            failedResult->content = errorMsg.c_str();
            failedResult->content_length = errorMsg.size();
            return failedResult;
        }

        shaderc_include_result* includeResult = new shaderc_include_result();
        includeResult->source_name = includeData->sourceName.c_str();
        includeResult->source_name_length = includeData->sourceName.size();
        includeResult->content = includeData->content.c_str();
        includeResult->content_length = includeData->content.size();
        includeResult->user_data = includeData;
        return includeResult;
    }

    void ShaderIncluder::ReleaseInclude(shaderc_include_result* data) {
        if (data) {
            delete static_cast<IncludeData*>(data->user_data);
            delete data;
        }
    }
} // namespace Axiom

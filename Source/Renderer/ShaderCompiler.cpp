#include "Renderer/ShaderCompiler.h"

#include "Renderer/ResourceSet.h"
#include "Renderer/ShaderIncluder.h"
#include "shaderc/env.h"
#include "shaderc/shaderc.h"
#include "shaderc/shaderc.hpp"
#include "shaderc/status.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Axiom {
    ShaderCompiler::ShaderCompiler(std::filesystem::path includeDir) : includeDir(includeDir), compiler() {
    }

    std::expected<ShaderSources, std::string> ShaderCompiler::split(const std::string& axsSource) {
        const size_t vertexStart = axsSource.find("#type vertex");
        const size_t fragmentStart = axsSource.find("#type fragment");

        if (vertexStart == std::string::npos && fragmentStart == std::string::npos) {
            return ShaderSources{.vertex = axsSource, .fragment = axsSource};
        }
        if (vertexStart == std::string::npos || fragmentStart == std::string::npos) {
            return std::unexpected<std::string>("Shader has only one '#type' section; use both or none");
        }

        return ShaderSources{.vertex = axsSource.substr(vertexStart + 13, fragmentStart - (vertexStart + 13)),
                             .fragment = axsSource.substr(fragmentStart + 15, std::string::npos)};
    }

    std::expected<CompiledShader, std::string> ShaderCompiler::compile(const ShaderSources& src, const std::string& name,
                                                                       std::span<const ShaderDefine> defines) const {
        auto compileStage = [&](const std::string& source, shaderc_shader_kind kind,
                                const char* stageDefine) -> std::expected<std::vector<uint32_t>, std::string> {
            shaderc::CompileOptions options = makeOptions();
            options.AddMacroDefinition(stageDefine, "1");
            for (const ShaderDefine& define : defines) {
                options.AddMacroDefinition(define.name, define.value);
            }

            shaderc::CompilationResult result = compiler.CompileGlslToSpv(source.c_str(), source.size(), kind, name.c_str(), "main", options);
            if (result.GetCompilationStatus() != shaderc_compilation_status_success) {
                return std::unexpected<std::string>(std::format("[{} {}] {}", name, stageDefine, result.GetErrorMessage()));
            }
            return std::vector<uint32_t>(result.begin(), result.end());
        };

        auto vertex = compileStage(src.vertex, shaderc_vertex_shader, "AX_STAGE_VERTEX");
        if (!vertex) {
            return std::unexpected<std::string>(vertex.error());
        }
        auto fragment = compileStage(src.fragment, shaderc_fragment_shader, "AX_STAGE_FRAGMENT");
        if (!fragment) {
            return std::unexpected<std::string>(fragment.error());
        }

        return CompiledShader{.vertex = std::move(vertex.value()), .fragment = std::move(fragment.value())};
    }

    shaderc::CompileOptions ShaderCompiler::makeOptions() const {
        shaderc::CompileOptions options{};
        options.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_4);
        options.SetIncluder(std::make_unique<ShaderIncluder>(includeDir));
        options.AddMacroDefinition("SET_GLOBAL_DATA", std::to_string(Bindings::GlobalDataSet));
        options.AddMacroDefinition("BINDING_GLOBAL_DATA", std::to_string(Bindings::GlobalDataBinding));
        options.AddMacroDefinition("SET_BINDLESS_TEXTURE", std::to_string(Bindings::BindlessTextureSet));
        options.AddMacroDefinition("BINDING_BINDLESS_TEXTURE", std::to_string(Bindings::BindlessTextureBinding));
        options.AddMacroDefinition("BINDING_BINDLESS_TEXTURE_SAMPLERS", std::to_string(Bindings::BindlessTextureSamplersBinding));
        options.AddMacroDefinition("SET_LIGHTING", std::to_string(Bindings::LightingSet));
        options.AddMacroDefinition("BINDING_SHADOW_MAP", std::to_string(Bindings::ShadowMapBinding));
        options.AddMacroDefinition("BINDING_SHADOW_SAMPLER", std::to_string(Bindings::ShadowSamplerBinding));

        return options;
    }

} // namespace Axiom

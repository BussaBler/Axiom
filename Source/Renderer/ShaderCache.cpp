#include "Renderer/ShaderCache.h"

#include "Asset/ShaderAsset.h"
#include "Asset/UUID.h"
#include "BuiltInShaders.h"
#include "Core/Log.h"
#include "Renderer/Shader.h"
#include "Renderer/ShaderCompiler.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Axiom {
    ShaderCache::ShaderCache(RenderHardwareInterface& rhi, AssetManager& assetManager, std::filesystem::path includeDir)
        : rhi(rhi), assetManager(assetManager), compiler(includeDir) {
        for (const auto entry : BuiltInShaders::Table) {
            builtIns[entry.name] = rhi.createShader(entry.vertex, entry.fragment);
        }
    }

    Shader* ShaderCache::get(UUID assetUuid, const ShaderVariantKey& variantKey) {
        const Entry entry{assetUuid, variantKey};
        if (auto it = cache.find(entry); it != cache.end()) {
            return it->second.get();
        }
        if (failed.contains(entry)) {
            return getErrorShader(variantKey);
        }

        std::shared_ptr<ShaderAsset> asset = assetManager.getAsset<ShaderAsset>(assetUuid);
        if (!asset) {
            failed.insert(entry);
            return getErrorShader(variantKey);
        }

        const std::string& name = assetManager.getMetadata(assetUuid).name;
        auto compiled = compiler.compile(asset->getSources(), name, definesFor(variantKey));
        if (!compiled) {
            AX_CORE_LOG_ERROR("Failed to compile shader '{}': {}", name, compiled.error());
            failed.insert(entry);
            return getErrorShader(variantKey);
        }

        auto [it, inserted] = cache.emplace(entry, rhi.createShader(compiled->vertex, compiled->fragment));
        return it->second.get();
    }

    Shader* ShaderCache::getBuiltIn(std::string_view name) {
        if (auto it = builtIns.find(name); it != builtIns.end()) {
            return it->second.get();
        }
        return nullptr;
    }

    void ShaderCache::invalidate(UUID assetUuid) {
        std::erase_if(failed, [assetUuid](const Entry& entry) { return entry.asset == assetUuid; });

        bool waited = false;
        for (auto it = cache.begin(); it != cache.end();) {
            if (it->first.asset != assetUuid) {
                ++it;
                continue;
            }
            if (!waited) {
                rhi.waitIdle();
                waited = true;
            }
            if (onShaderDestroyed) {
                onShaderDestroyed(it->second.get());
            }
            it = cache.erase(it);
        }
    }

    Shader* ShaderCache::getErrorShader(const ShaderVariantKey& variantKey) {
        const Entry entry{AssetManager::ERROR_SHADER_HANDLE, variantKey};
        AX_CORE_ASSERT(!failed.contains(entry), "The error shader itself failed to compile");
        return get(AssetManager::ERROR_SHADER_HANDLE, variantKey);
    }

    std::vector<ShaderDefine> ShaderCache::definesFor(const ShaderVariantKey& variantKey) const {
        static constexpr std::array<const char*, 2> PASS_DEFINES = {"AX_PASS_FORWARD", "AX_PASS_SHADOW"};
        static constexpr std::array<std::pair<ShaderFeature, const char*>, 2> FEATURES_DEFINES = {
            {{ShaderFeature::AlphaClip, "AX_ALPHA_CLIP"}, {ShaderFeature::ReceiveShadows, "AX_RECEIVE_SHADOWS"}}};

        std::vector<ShaderDefine> defines;
        defines.push_back(ShaderDefine{PASS_DEFINES[static_cast<size_t>(variantKey.pass)]});
        for (const auto& [feature, name] : FEATURES_DEFINES) {
            if (variantKey.features & static_cast<uint32_t>(feature)) {
                defines.push_back(ShaderDefine{name});
            }
        }
        return defines;
    }
} // namespace Axiom

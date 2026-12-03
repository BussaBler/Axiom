#pragma once

#include "Asset/AssetManager.h"
#include "Asset/UUID.h"
#include "Renderer/RenderHardwareInterface.h"
#include "Renderer/Shader.h"
#include "Renderer/ShaderCompiler.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
namespace Axiom {
    enum class ShaderPass { Forward, Shadow };

    enum class ShaderFeature : uint32_t {
        AlphaClip = 1u << 0,
        ReceiveShadows = 1u << 1,
    };

    struct ShaderVariantKey {
        ShaderPass pass = ShaderPass::Forward;
        uint32_t features = 0;

        bool operator==(const ShaderVariantKey&) const = default;
    };

    class ShaderCache {
      private:
        struct Entry {
            UUID asset;
            ShaderVariantKey variantKey;
            bool operator==(const Entry&) const = default;
        };

        struct EntryHash {
            size_t operator()(const Entry& entry) const noexcept {
                size_t seed = 0;
                std::hash<uint64_t> hasher{};
                seed ^= hasher(entry.asset) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
                seed ^= hasher(entry.variantKey.features) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
                seed ^= hasher(static_cast<uint64_t>(entry.variantKey.pass)) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
                return seed;
            }
        };

      public:
        ShaderCache(RenderHardwareInterface& rhi, AssetManager& assetManager, std::filesystem::path includeDir);

        Shader* get(UUID assetUuid, const ShaderVariantKey& variantKey);
        Shader* getBuiltIn(std::string_view name);

        void invalidate(UUID assetUuid);
        inline void setOnShaderDestroyed(std::function<void(Shader*)> callback) { onShaderDestroyed = std::move(callback); }

      private:
        Shader* getErrorShader(const ShaderVariantKey& variantKey);
        std::vector<ShaderDefine> definesFor(const ShaderVariantKey& variantKey) const;

      private:
        RenderHardwareInterface& rhi;
        AssetManager& assetManager;
        ShaderCompiler compiler;
        std::unordered_map<Entry, std::unique_ptr<Shader>, EntryHash> cache;
        std::unordered_map<std::string_view, std::unique_ptr<Shader>> builtIns;
        std::unordered_set<Entry, EntryHash> failed;
        std::function<void(Shader*)> onShaderDestroyed;
    };
} // namespace Axiom

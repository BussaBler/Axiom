#pragma once
#include "Asset.h"
#include "Renderer/ShaderCompiler.h"

#include <utility>

namespace Axiom {
    class ShaderAsset : public Asset {
      public:
        ShaderAsset(UUID handle, const std::string& name, const ShaderSources& sources) : Asset(handle, AssetType::Shader, name), sources(std::move(sources)) {}
        ~ShaderAsset() = default;

        const ShaderSources& getSources() const { return sources; }

        void setSources(const ShaderSources& newSources) { sources = std::move(newSources); }

      private:
        ShaderSources sources;
    };
} // namespace Axiom

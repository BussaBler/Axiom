#include "Renderer/SceneRenderer.h"

#include "Renderer/DebugRenderer.h"
#include "Renderer/ForwardRenderPipeline.h"
#include "Renderer/PSOManager.h"
#include "Renderer/RenderGraph.h"
#include "Renderer/RenderHardwareInterface.h"
#include "Renderer/RenderPipeline.h"

#include <memory>

namespace Axiom {
    SceneRenderer::SceneRenderer(RenderHardwareInterface& rhi, PSOManager& psoManager, AssetManager& assetManager, ShaderCache& shaderCache,
                                 TextureRegistry& textureRegistry)
        : rhi(rhi), assetManager(assetManager), textureRegistry(textureRegistry) {
        debugRenderer = std::make_unique<DebugRenderer>(rhi, shaderCache, psoManager);
        frp = std::make_unique<ForwardRenderPipeline>(rhi, assetManager, shaderCache, psoManager, textureRegistry, *debugRenderer);
    }

    void SceneRenderer::beginFrame() {
        views.clear();
        debugRenderer->beginFrame();
    }

    void SceneRenderer::submitView(const RenderContext& view) {
        views.push_back(view);
    }

    void SceneRenderer::addToRenderGraph(RenderGraph& renderGraph) {
        debugRenderer->upload();
        frp->beginFrame();
        for (const RenderContext& view : views) {
            frp->buildRenderGraph(renderGraph, view);
        }
    }
} // namespace Axiom

#pragma once
#include "Asset/AssetManager.h"
#include "Asset/MaterialAsset.h"
#include "Asset/MeshAsset.h"
#include "Math/Mat.h"
#include "Math/Vec.h"
#include "Renderer/Buffer.h"
#include "Renderer/CommandBuffer.h"
#include "Renderer/PSOManager.h"
#include "Renderer/Pipeline.h"
#include "Renderer/RenderFeature.h"
#include "Renderer/RenderGraph.h"
#include "Renderer/RenderHardwareInterface.h"
#include "Renderer/RenderPass.h"
#include "Renderer/RenderPipeline.h"
#include "Renderer/ResourceLayout.h"
#include "Renderer/ResourceSet.h"
#include "Renderer/Sampler.h"
#include "Renderer/ShaderCache.h"
#include "Renderer/Texture.h"
#include "Renderer/TextureRegistry.h"
#include "Scene/Scene.h"

#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace Axiom {
    struct GlobalResourceData {
        Scene* scene;
        RGTextureHandle colorBuffer;
        RGTextureHandle depthBuffer;
        RGTextureHandle shadowMap;
        uint32_t viewportIndex = 0;
        Math::Vec3 gizmoPosition = Math::Vec3::zero();
    };

    struct OpaquePassData {
        RGTextureHandle renderTarget;
        RGTextureHandle depthTarget;
        RGTextureHandle shadowMap;
        uint32_t viewportIndex = 0;
    };

    struct ShadowPassData {
        RGTextureHandle shadowMap;
        uint32_t viewportIndex = 0;
    };

    struct GizmosPassData {
        Scene* scene;
        RGTextureHandle renderTarget;
        RGTextureHandle depthTarget;
        uint8_t viewportIndex = 0;
        Math::Vec3 gizmosPosition = Math::Vec3::zero();
    };

    class ForwardRenderPipeline : public RenderPipeline {
      public:
        ForwardRenderPipeline(RenderHardwareInterface& rhi, AssetManager& assetManager, ShaderCache& shaderCache, PSOManager& psoManager,
                              TextureRegistry& textureRegistry);
        ~ForwardRenderPipeline();

        void beginFrame() override;
        void buildRenderGraph(RenderGraph& renderGraph, const RenderContext& context) override;

        inline void addRenderFeature(std::unique_ptr<RenderFeature> renderFeature) { renderFeatures.push_back(std::move(renderFeature)); }

      private:
        void createGlobalData();
        void createShadowPassData();
        void createOpaquePassData();
        void createSpritePassData();
        void createSkyboxPassData();
        void createWorldGridPassData();
        void createGizmosPassData();

        void updateGlobalData(const RenderContext& context, uint32_t viewportIndex);
        void collectDrawList(Scene* scene, uint32_t viewportIndex);
        void drawScene(CommandBuffer* commandBuffer, uint32_t viewportIndex, ShaderPass pass, Format colorFormat, Format depthFormat);

        void shadowPass(const Texture* shadowMap, CommandBuffer* commandBuffer, uint32_t viewportIndex);
        void opaquePass(const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer, uint32_t viewportIndex);
        void spritePass(Scene* scene, const Texture* renderTarget, const Texture* depthtarget, CommandBuffer* commandBuffer, uint32_t viewportIndex);
        void skyboxPass(Scene* scene, const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer);
        void transparentPass(Scene* scene, const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer);
        void worldGridPass(Scene* scene, const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer);
        void gizmosPass(Scene* scene, const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer, const Math::Vec3& gizmoPosition);

        void injectRenderFeatures(RenderInjectionPoint injectionPoint, RenderGraph& renderGraph, const RenderContext& context);

      private:
        struct GlobalData {
            Math::Mat4 viewMatrix = Math::Mat4::identity();
            Math::Mat4 projectionMatrix = Math::Mat4::identity();
            Math::Vec4 cameraPosition = Math::Vec4(0.0f, 0.0f, 0.0f, 1.0f);
            Math::Vec4 ambientColor = Math::Vec4(0.15f, 0.15f, 0.15f, 1.0f);
            Math::Vec4 mainLightDirection = Math::Vec4(0.0f, -1.0f, 0.0f, 0.0f);
            Math::Vec4 mainLightColor = Math::Vec4(1.0f, 1.0f, 1.0f, 1.0f);
            Math::Mat4 lightViewProjection = Math::Mat4::identity();
            Math::Vec4 shadowParams = Math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        };
        static_assert(sizeof(GlobalData) == 272, "GlobalData must match the std140 layout of ViewData in Common.axsinc");

        struct DrawCommand {
            Math::Mat4 model = Math::Mat4::identity();
            std::shared_ptr<MeshAsset> meshAsset = nullptr;
            std::shared_ptr<MaterialAsset> materialAsset = nullptr;

            bool operator<(const DrawCommand& other) const {
                if (materialAsset->getShader() != other.materialAsset->getShader()) {
                    return materialAsset->getShader() < other.materialAsset->getShader();
                }
                return materialAsset->getHandle() < other.materialAsset->getHandle();
            }
        };

      private:
        static constexpr uint32_t GLOBAL_DATA_ALIGNMENT = 256;
        static constexpr uint32_t INSTANCE_DATA_ALIGNMENT = 256;
        static constexpr uint8_t MAX_VIEWPORTS = 10;
        static constexpr uint32_t MAX_INSTANCES_PER_FRAME = 10000;
        static constexpr uint32_t MAX_SPRITE_INSTANCES_PER_FRAME = 1000;
        static constexpr uint32_t SHADOW_MAP_SIZE = 2048;
        static constexpr float SHADOW_DISTANCE = 25.0f;
        static constexpr float SHADOW_CASTER_EXTENSION = 50.0f;
        static constexpr float SHADOW_DEPTH_BIAS = 0.0005f;
        static constexpr float SHADOW_SLOPE_BIAS = 2.0f;
        static constexpr float SHADOW_NORMAL_OFFSET_TEXELS = 1.5f;

        struct ViewDrawData {
            std::vector<DrawCommand> drawList;
            uint32_t instanceOffset = 0;
        };

        RenderHardwareInterface& rhi;
        AssetManager& assetManager;
        ShaderCache& shaderCache;
        PSOManager& psoManager;
        TextureRegistry& textureRegistry;

        uint32_t globalDataAllocations = 0;
        uint32_t totalInstanceCount = 0;
        uint32_t currentFrameIndex = 0;

        GlobalData globalData;
        std::unique_ptr<ResourceLayout> globalDataResourceLayout;
        std::vector<std::unique_ptr<ResourceSet>> globalDataResourceSets;
        std::vector<std::unique_ptr<Buffer>> globalDataBuffers;

        std::array<ViewDrawData, MAX_VIEWPORTS> viewDrawData;

        RenderPass shadowRenderPass;
        std::vector<std::unique_ptr<Texture>> shadowMaps;
        std::unique_ptr<Sampler> shadowSampler;
        std::unique_ptr<ResourceLayout> lightingResourceLayout;
        std::vector<std::unique_ptr<ResourceSet>> lightingResourceSets;

        RenderPass opaqueRenderPass;
        std::unique_ptr<ResourceLayout> instanceResourceLayout;
        std::vector<std::unique_ptr<ResourceSet>> instanceResourceSets;
        std::vector<std::unique_ptr<Buffer>> instanceSSBOs;

        RenderPass spriteRenderPass;
        std::unique_ptr<Buffer> spriteVertexBuffer;
        std::unique_ptr<Buffer> spriteIndexBuffer;
        std::unique_ptr<ResourceLayout> spriteInstanceResourceLayout;
        std::vector<std::unique_ptr<ResourceSet>> spriteInstanceResourceSets;
        std::vector<std::unique_ptr<Buffer>> spriteInstanceSSBOs;
        std::unique_ptr<Pipeline> spritePipeline;

        RenderPass skyboxRenderPass;
        std::unique_ptr<Buffer> skyboxVertexBuffer;
        std::unique_ptr<Buffer> skyboxIndexBuffer;
        std::unique_ptr<Pipeline> skyboxPipeline;

        RenderPass worldGridRenderPass;
        std::unique_ptr<Pipeline> worldGridPipeline;

        RenderPass gizmosRenderPass;
        UUID gizmosMeshHandle;
        std::unique_ptr<Pipeline> gizmosPipeline;

        std::vector<std::unique_ptr<RenderFeature>> renderFeatures;
    };
} // namespace Axiom

#include "axpch.h"

#include "ForwardRenderPipeline.h"

#include "Asset/MeshAsset.h"
#include "Asset/UUID.h"
#include "Core/Assert.h"
#include "ECS/Components/DirectionalLightComponent.h"
#include "ECS/Components/MeshComponent.h"
#include "ECS/Components/Sprite2DComponent.h"
#include "ECS/Components/TransformComponent.h"
#include "Math/Color.h"
#include "Math/Mat.h"
#include "Math/Vec.h"
#include "Renderer/Buffer.h"
#include "Renderer/CommandBuffer.h"
#include "Renderer/Pipeline.h"
#include "Renderer/RenderFeature.h"
#include "Renderer/RenderGraph.h"
#include "Renderer/RenderPass.h"
#include "Renderer/RenderPipeline.h"
#include "Renderer/ResourceLayout.h"
#include "Renderer/ResourceSet.h"
#include "Renderer/ShaderCache.h"
#include "Renderer/Texture.h"
#include "Renderer/TextureRegistry.h"
#include "Scene/Scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace Axiom {
    namespace {
        Math::Mat4 shadowOrthographic(float left, float right, float bottom, float top, float zNear, float zFar) {
            Math::Mat4 result = Math::Mat4::identity();
            result[0] = Math::Vec4(2.0f / (right - left), 0.0f, 0.0f, 0.0f);
            result[1] = Math::Vec4(0.0f, 2.0f / (top - bottom), 0.0f, 0.0f);
            result[2] = Math::Vec4(0.0f, 0.0f, 1.0f / (zNear - zFar), 0.0f);
            result[3] = Math::Vec4(-(right + left) / (right - left), -(top + bottom) / (top - bottom), zNear / (zNear - zFar), 1.0f);
            return result;
        }

        const std::vector<VertexBindingDescription>& meshVertexBindings() {
            static const std::vector<VertexBindingDescription> bindings = {{.binding = 0, .stride = sizeof(MeshVertex), .inputRate = VertexInputRate::Vertex}};
            return bindings;
        }

        const std::vector<VertexAttributeDescription>& meshVertexAttributes() {
            static const std::vector<VertexAttributeDescription> attributes = {
                {.location = 0, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = offsetof(MeshVertex, position)},
                {.location = 1, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = offsetof(MeshVertex, normal)},
                {.location = 2, .binding = 0, .format = Format::R32G32Sfloat, .offset = offsetof(MeshVertex, uv)},
            };
            return attributes;
        }
    } // namespace

    ForwardRenderPipeline::ForwardRenderPipeline(RenderHardwareInterface& rhi, AssetManager& assetManager, ShaderCache& shaderCache, PSOManager& psoManager,
                                                 TextureRegistry& textureRegistry)
        : rhi(rhi), assetManager(assetManager), shaderCache(shaderCache), psoManager(psoManager), textureRegistry(textureRegistry) {
        createGlobalData();
        createShadowPassData();
        createOpaquePassData();
        createSkyboxPassData();
        createSpritePassData();
        createWorldGridPassData();
        createGizmosPassData();
    }

    ForwardRenderPipeline::~ForwardRenderPipeline() {
    }

    void ForwardRenderPipeline::beginFrame() {
        globalDataAllocations = 0;
        totalInstanceCount = 0;
    }

    void ForwardRenderPipeline::buildRenderGraph(RenderGraph& renderGraph, const RenderContext& context) {
        AX_CORE_ASSERT(globalDataAllocations < MAX_VIEWPORTS, "Exceeded maximum viewports per frame");

        uint32_t currentViewportIndex = globalDataAllocations++;
        currentFrameIndex = rhi.getCurrentFrameIndex();

        updateGlobalData(context, currentViewportIndex);
        globalDataBuffers[currentFrameIndex]->setData(&globalData, sizeof(GlobalData), currentViewportIndex * sizeof(GlobalData));
        collectDrawList(context.targetScene, currentViewportIndex);

        RGTextureHandle colorBufferHandle = renderGraph.importTexture("ColorBuffer", context.renderTarget);
        RGTextureHandle depthBufferHandle = renderGraph.importTexture("DepthBuffer", context.depthTarget);
        RGTextureHandle shadowMapHandle = renderGraph.importTexture("ShadowMap", shadowMaps[currentFrameIndex].get());

        renderGraph.addBlackboardData<GlobalResourceData>({.scene = context.targetScene,
                                                           .colorBuffer = colorBufferHandle,
                                                           .depthBuffer = depthBufferHandle,
                                                           .shadowMap = shadowMapHandle,
                                                           .viewportIndex = currentViewportIndex,
                                                           .gizmoPosition = context.gizmosPosition});

        renderGraph.addPass<ShadowPassData>("Shadow Pass", [this](PassBuilder& builder, ShadowPassData& passData, Blackboard& blackboard) {
            const auto& resourceData = blackboard.get<GlobalResourceData>();
            builder.writeTexture(resourceData.shadowMap, TextureState::DepthStencilTarget);
            passData.shadowMap = resourceData.shadowMap;
            passData.viewportIndex = resourceData.viewportIndex;

            return [this](const ShadowPassData& passData, const PassResources& resources, CommandBuffer* cmd, const Blackboard& blackboard,
                          const FrameContext& frameCtx) { shadowPass(resources.getTexture(passData.shadowMap), cmd, passData.viewportIndex); };
        });

        injectRenderFeatures(RenderInjectionPoint::BeforeOpaque, renderGraph, context);
        renderGraph.addPass<OpaquePassData>("Opaque Pass", [this](PassBuilder& builder, OpaquePassData& passData, Blackboard& blackboard) {
            const auto& resourceData = blackboard.get<GlobalResourceData>();
            builder.readTexture(resourceData.shadowMap, TextureState::ShaderResource);
            builder.writeTexture(resourceData.colorBuffer, TextureState::RenderTarget);
            builder.writeTexture(resourceData.depthBuffer, TextureState::DepthStencilTarget);
            passData.renderTarget = resourceData.colorBuffer;
            passData.depthTarget = resourceData.depthBuffer;
            passData.shadowMap = resourceData.shadowMap;
            passData.viewportIndex = resourceData.viewportIndex;

            return [this](const OpaquePassData& passData, const PassResources& resources, CommandBuffer* cmd, const Blackboard& blackboard,
                          const FrameContext& frameCtx) {
                opaquePass(resources.getTexture(passData.renderTarget), resources.getTexture(passData.depthTarget), cmd, passData.viewportIndex);
            };
        });
        injectRenderFeatures(RenderInjectionPoint::AfterOpaque, renderGraph, context);

        injectRenderFeatures(RenderInjectionPoint::BeforeSkybox, renderGraph, context);
        if (context.shouldDrawSkybox) {
            renderGraph.addPass<DefaultPassData>("Skybox Pass", [this](PassBuilder& builder, DefaultPassData& passData, Blackboard& blackboard) {
                const auto& resourceData = blackboard.get<GlobalResourceData>();
                builder.writeTexture(resourceData.colorBuffer, TextureState::RenderTarget);
                builder.writeTexture(resourceData.depthBuffer, TextureState::DepthStencilTarget);
                passData.renderTarget = resourceData.colorBuffer;
                passData.depthTarget = resourceData.depthBuffer;
                passData.scene = resourceData.scene;

                return [this](const DefaultPassData& passData, const PassResources& resources, CommandBuffer* cmd, const Blackboard& blackboard,
                              const FrameContext& frameCtx) {
                    skyboxPass(passData.scene, resources.getTexture(passData.renderTarget), resources.getTexture(passData.depthTarget), cmd);
                };
            });
        }
        injectRenderFeatures(RenderInjectionPoint::AfterSkybox, renderGraph, context);

        renderGraph.addPass<DefaultPassData>("Sprite Pass", [this](PassBuilder& builder, DefaultPassData& passData, Blackboard& blackboard) {
            const auto& resourceData = blackboard.get<GlobalResourceData>();
            builder.writeTexture(resourceData.colorBuffer, TextureState::RenderTarget);
            builder.writeTexture(resourceData.depthBuffer, TextureState::DepthStencilTarget);
            passData.renderTarget = resourceData.colorBuffer;
            passData.depthTarget = resourceData.depthBuffer;
            passData.scene = resourceData.scene;
            passData.viewportIndex = resourceData.viewportIndex;

            return [this](const DefaultPassData& passData, const PassResources& resources, CommandBuffer* cmd, const Blackboard& blackboard,
                          const FrameContext& frameCtx) {
                spritePass(passData.scene, resources.getTexture(passData.renderTarget), resources.getTexture(passData.depthTarget), cmd,
                           passData.viewportIndex);
            };
        });

        if (context.shouldDrawWorldGrid) {
            renderGraph.addPass<DefaultPassData>("World Grid Pass", [this](PassBuilder& builder, DefaultPassData& passData, Blackboard& blackboard) {
                const auto& resourceData = blackboard.get<GlobalResourceData>();
                builder.writeTexture(resourceData.colorBuffer, TextureState::RenderTarget);
                builder.writeTexture(resourceData.depthBuffer, TextureState::DepthStencilTarget);
                passData.renderTarget = resourceData.colorBuffer;
                passData.depthTarget = resourceData.depthBuffer;
                passData.scene = resourceData.scene;

                return [this](const DefaultPassData& passData, const PassResources& resources, CommandBuffer* cmd, const Blackboard& blackboard,
                              const FrameContext& frameCtx) {
                    worldGridPass(passData.scene, resources.getTexture(passData.renderTarget), resources.getTexture(passData.depthTarget), cmd);
                };
            });
        }
        if (context.shouldDrawGizmos) {
            renderGraph.addPass<GizmosPassData>("Gizmos Pass", [this](PassBuilder& builder, GizmosPassData& passData, Blackboard& blackboard) {
                const auto& resourceData = blackboard.get<GlobalResourceData>();
                builder.writeTexture(resourceData.colorBuffer, TextureState::RenderTarget);
                builder.writeTexture(resourceData.depthBuffer, TextureState::DepthStencilTarget);
                passData.renderTarget = resourceData.colorBuffer;
                passData.depthTarget = resourceData.depthBuffer;
                passData.scene = resourceData.scene;
                passData.gizmosPosition = resourceData.gizmoPosition;

                return [this](const GizmosPassData& passData, const PassResources& resources, CommandBuffer* cmd, const Blackboard& blackboard,
                              const FrameContext& frameCtx) {
                    gizmosPass(passData.scene, resources.getTexture(passData.renderTarget), resources.getTexture(passData.depthTarget), cmd,
                               passData.gizmosPosition);
                };
            });
        }
    }

    void ForwardRenderPipeline::createGlobalData() {
        globalData = {};
        std::vector<ResourceLayout::BindingCreateInfo> bindingsCreateInfo(1);
        bindingsCreateInfo[0].binding = Bindings::GlobalDataBinding;
        bindingsCreateInfo[0].type = ResourceType::UniformBuffer;
        bindingsCreateInfo[0].stages = ShaderStage::Vertex | ShaderStage::Fragment;
        bindingsCreateInfo[0].count = 1;
        globalDataResourceLayout = rhi.createResourceLayout(bindingsCreateInfo);

        globalDataResourceSets.resize(rhi.MAX_FRAMES_IN_FLIGHT);
        globalDataBuffers.resize(rhi.MAX_FRAMES_IN_FLIGHT);
        for (uint32_t i = 0; i < rhi.MAX_FRAMES_IN_FLIGHT; i++) {
            globalDataResourceSets[i] = rhi.createResourceSet(globalDataResourceLayout.get());

            Buffer::CreateInfo globalDataBufferCreateInfo = {
                .size = sizeof(GlobalData) * MAX_VIEWPORTS, .usage = BufferUsage::Uniform, .memoryUsage = MemoryUsage::GPUandCPU};
            globalDataBuffers[i] = rhi.createBuffer(globalDataBufferCreateInfo);

            Buffer* bufferData[] = {globalDataBuffers[i].get()};
            std::vector<ResourceSet::Binding> bindingUpdateInfo(1);
            bindingUpdateInfo[0].binding = Bindings::GlobalDataBinding;
            bindingUpdateInfo[0].type = ResourceType::UniformBuffer;
            bindingUpdateInfo[0].stages = ShaderStage::Vertex | ShaderStage::Fragment;
            bindingUpdateInfo[0].data = bufferData;
            globalDataResourceSets[i]->update(bindingUpdateInfo);
        }
    }

    void ForwardRenderPipeline::createShadowPassData() {
        RenderAttachment depthAttachment = {.loadOp = LoadOp::Clear, .storeOp = StoreOp::Store, .clearDepth = 1.0f};
        shadowRenderPass = {};
        shadowRenderPass.colorAttachmentCount = 0;
        shadowRenderPass.depthAttachment = depthAttachment;
        shadowRenderPass.hasDepthAttachment = true;
        shadowRenderPass.width = SHADOW_MAP_SIZE;
        shadowRenderPass.height = SHADOW_MAP_SIZE;

        Sampler::CreateInfo samplerCreateInfo = {.adressMode = SamplerAddressMode::ClampToEdge,
                                                 .filterMode = SamplerFilterMode::Linear,
                                                 .mipmapFilterMode = SamplerFilterMode::Nearest,
                                                 .compareEnable = true,
                                                 .compareOp = CompareOp::LessEqual};
        shadowSampler = rhi.createSampler(samplerCreateInfo);

        std::vector<ResourceLayout::BindingCreateInfo> bindingsCreateInfo(2);
        bindingsCreateInfo[0] = {.binding = Bindings::ShadowMapBinding, .type = ResourceType::Texture2D, .stages = ShaderStage::Fragment, .count = 1};
        bindingsCreateInfo[1] = {.binding = Bindings::ShadowSamplerBinding, .type = ResourceType::Sampler, .stages = ShaderStage::Fragment, .count = 1};
        lightingResourceLayout = rhi.createResourceLayout(bindingsCreateInfo);

        Texture::CreateInfo shadowMapCreateInfo = {.width = SHADOW_MAP_SIZE,
                                                   .height = SHADOW_MAP_SIZE,
                                                   .mipLevels = 1,
                                                   .arrayLayers = 1,
                                                   .format = Format::D32sFloat,
                                                   .usage = TextureUsage::Sampled | TextureUsage::DepthStencilAttachment,
                                                   .aspect = TextureAspect::Depth,
                                                   .memoryUsage = MemoryUsage::GPUOnly};

        shadowMaps.resize(rhi.MAX_FRAMES_IN_FLIGHT);
        lightingResourceSets.resize(rhi.MAX_FRAMES_IN_FLIGHT);
        for (uint32_t i = 0; i < rhi.MAX_FRAMES_IN_FLIGHT; i++) {
            shadowMaps[i] = rhi.createTexture(shadowMapCreateInfo);
            lightingResourceSets[i] = rhi.createResourceSet(lightingResourceLayout.get());

            Texture* textures[] = {shadowMaps[i].get()};
            Sampler* samplers[] = {shadowSampler.get()};
            std::vector<ResourceSet::Binding> bindingsUpdateInfo(2);
            bindingsUpdateInfo[0].binding = Bindings::ShadowMapBinding;
            bindingsUpdateInfo[0].type = ResourceType::Texture2D;
            bindingsUpdateInfo[0].stages = ShaderStage::Fragment;
            bindingsUpdateInfo[0].data = std::span<Texture*>(textures);
            bindingsUpdateInfo[1].binding = Bindings::ShadowSamplerBinding;
            bindingsUpdateInfo[1].type = ResourceType::Sampler;
            bindingsUpdateInfo[1].stages = ShaderStage::Fragment;
            bindingsUpdateInfo[1].data = std::span<Sampler*>(samplers);
            lightingResourceSets[i]->update(bindingsUpdateInfo);
        }
    }

    void ForwardRenderPipeline::createOpaquePassData() {
        RenderAttachment colorAttachment = {.loadOp = LoadOp::Clear, .storeOp = StoreOp::Store, .clearColor = Color::transparent()};
        RenderAttachment depthAttachment = {.loadOp = LoadOp::Clear, .storeOp = StoreOp::Store, .clearDepth = 1.0f};
        opaqueRenderPass = {};
        opaqueRenderPass.colorAttachments[0] = colorAttachment;
        opaqueRenderPass.colorAttachmentCount = 1;
        opaqueRenderPass.depthAttachment = depthAttachment;
        opaqueRenderPass.hasDepthAttachment = true;

        std::vector<ResourceLayout::BindingCreateInfo> bindingsCreateInfo(1);
        bindingsCreateInfo[0].binding = 1;
        bindingsCreateInfo[0].type = ResourceType::StorageBuffer;
        bindingsCreateInfo[0].stages = ShaderStage::Vertex;
        bindingsCreateInfo[0].count = 1;
        instanceResourceLayout = rhi.createResourceLayout(bindingsCreateInfo);

        instanceResourceSets.resize(rhi.MAX_FRAMES_IN_FLIGHT);
        instanceSSBOs.resize(rhi.MAX_FRAMES_IN_FLIGHT);
        for (uint32_t i = 0; i < rhi.MAX_FRAMES_IN_FLIGHT; i++) {
            instanceResourceSets[i] = rhi.createResourceSet(instanceResourceLayout.get());

            Buffer::CreateInfo instanceSSBOCreateInfo = {
                .size = sizeof(Math::Mat4) * MAX_INSTANCES_PER_FRAME, .usage = BufferUsage::Storage, .memoryUsage = MemoryUsage::GPUandCPU};
            instanceSSBOs[i] = rhi.createBuffer(instanceSSBOCreateInfo);

            Buffer* bufferData[] = {instanceSSBOs[i].get()};
            std::vector<ResourceSet::Binding> bindingsUpdateInfo(1);
            bindingsUpdateInfo[0].binding = 1;
            bindingsUpdateInfo[0].type = ResourceType::StorageBuffer;
            bindingsUpdateInfo[0].stages = ShaderStage::Vertex;
            bindingsUpdateInfo[0].data = bufferData;
            instanceResourceSets[i]->update(bindingsUpdateInfo);
        }
    }

    void ForwardRenderPipeline::createSpritePassData() {
        RenderAttachment colorAttachment = {.loadOp = LoadOp::Load, .storeOp = StoreOp::Store};
        RenderAttachment depthAttachment = {.loadOp = LoadOp::Load, .storeOp = StoreOp::Store};
        spriteRenderPass = {};
        spriteRenderPass.colorAttachments[0] = colorAttachment;
        spriteRenderPass.colorAttachmentCount = 1;
        spriteRenderPass.depthAttachment = depthAttachment;
        spriteRenderPass.hasDepthAttachment = true;

        struct QuadVertex {
            Math::Vec3 postion;
            Math::Vec2 uv;
        };

        std::vector<QuadVertex> quadVertices = {
            {{-0.5f, -0.5f, 0.0f}, {0.0f, 0.0f}}, {{0.5f, -0.5f, 0.0f}, {1.0f, 0.0f}}, {{0.5f, 0.5f, 0.0f}, {1.0f, 1.0f}}, {{-0.5f, 0.5f, 0.0f}, {0.0f, 1.0f}}};
        std::vector<uint32_t> quadIndices = {0, 1, 2, 2, 3, 0};

        Buffer::CreateInfo spriteVertexBufferCreateInfo = {
            .size = sizeof(QuadVertex) * quadVertices.size(), .usage = BufferUsage::Vertex | BufferUsage::TransferDst, .memoryUsage = MemoryUsage::GPUOnly};
        spriteVertexBuffer = rhi.createBuffer(spriteVertexBufferCreateInfo);

        Buffer::CreateInfo spriteVBStagingCreateInfo = {
            .size = spriteVertexBufferCreateInfo.size, .usage = BufferUsage::TransferSrc, .memoryUsage = MemoryUsage::GPUandCPU};
        auto spriteVBStaging = rhi.createBuffer(spriteVBStagingCreateInfo);
        spriteVBStaging->setData<QuadVertex>(quadVertices);

        Buffer::CreateInfo spriteIndexBufferCreateInfo = {
            .size = sizeof(uint32_t) * quadIndices.size(), .usage = BufferUsage::Index | BufferUsage::TransferDst, .memoryUsage = MemoryUsage::GPUOnly};
        spriteIndexBuffer = rhi.createBuffer(spriteIndexBufferCreateInfo);

        Buffer::CreateInfo spriteIBStagingCreateInfo = {
            .size = spriteIndexBufferCreateInfo.size, .usage = BufferUsage::TransferSrc, .memoryUsage = MemoryUsage::GPUandCPU};
        auto spriteIBStaging = rhi.createBuffer(spriteIBStagingCreateInfo);
        spriteIBStaging->setData<uint32_t>(quadIndices);

        auto cmd = rhi.beginSingleTimeCommands();
        cmd->copyBuffer(spriteVBStaging.get(), spriteVertexBuffer.get(), spriteVertexBufferCreateInfo.size);
        cmd->copyBuffer(spriteIBStaging.get(), spriteIndexBuffer.get(), spriteIndexBufferCreateInfo.size);
        rhi.endSingleTimeCommands(cmd.get());

        std::vector<ResourceLayout::BindingCreateInfo> bindingsCreateInfo(1);
        bindingsCreateInfo[0].binding = 0;
        bindingsCreateInfo[0].type = ResourceType::StorageBuffer;
        bindingsCreateInfo[0].stages = ShaderStage::Vertex | ShaderStage::Fragment;
        bindingsCreateInfo[0].count = 1;
        spriteInstanceResourceLayout = rhi.createResourceLayout(bindingsCreateInfo);

        struct GPUInstanceData {
            Math::Mat4 modelMatrix;
            Math::Vec4 color;
            uint32_t textureIndex;
            float padding[3];
        };

        spriteInstanceResourceSets.resize(rhi.MAX_FRAMES_IN_FLIGHT);
        spriteInstanceSSBOs.resize(rhi.MAX_FRAMES_IN_FLIGHT);
        for (uint32_t i = 0; i < rhi.MAX_FRAMES_IN_FLIGHT; i++) {
            spriteInstanceResourceSets[i] = rhi.createResourceSet(spriteInstanceResourceLayout.get());

            Buffer::CreateInfo spriteInstanceSSBOCreateInfo = {
                .size = sizeof(GPUInstanceData) * MAX_SPRITE_INSTANCES_PER_FRAME, .usage = BufferUsage::Storage, .memoryUsage = MemoryUsage::GPUandCPU};
            spriteInstanceSSBOs[i] = rhi.createBuffer(spriteInstanceSSBOCreateInfo);

            Buffer* bufferData[] = {spriteInstanceSSBOs[i].get()};
            std::vector<ResourceSet::Binding> bindingsUpdateInfo(1);
            bindingsUpdateInfo[0].binding = 0;
            bindingsUpdateInfo[0].type = ResourceType::StorageBuffer;
            bindingsUpdateInfo[0].stages = ShaderStage::Vertex | ShaderStage::Fragment;
            bindingsUpdateInfo[0].data = bufferData;
            spriteInstanceResourceSets[i]->update(bindingsUpdateInfo);
        }

        Shader* spriteShader = shaderCache.getBuiltIn("Sprite2D");

        std::vector<VertexBindingDescription> vertexBindings = {{.binding = 0, .stride = sizeof(QuadVertex), .inputRate = VertexInputRate::Vertex}};
        std::vector<VertexAttributeDescription> vertexAttributes = {
            {.location = 0, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = 0},
            {.location = 1, .binding = 0, .format = Format::R32G32Sfloat, .offset = offsetof(QuadVertex, uv)}};

        Pipeline::CreateInfo pipelineCreateInfo = {
            .shader = spriteShader,
            .vertexBindings = vertexBindings,
            .vertexAttributes = vertexAttributes,
            .topology = PrimitiveTopology::TriangleList,
            .polygonMode = PolygonMode::Fill,
            .cullMode = CullMode::None,
            .frontFaceClockwise = true,
            .enableBlending = true,
            .enableDepthTest = true,
            .enableDepthWrite = false,
            .colorAttachmentFormats = {rhi.getRenderTargetFormat()},
            .depthAttachmentFormat = rhi.getDepthTextureFormat(),
            .resourceLayouts = {globalDataResourceLayout.get(), spriteInstanceResourceLayout.get(), textureRegistry.getResourceLayout()}};
        spritePipeline = rhi.createPipeline(pipelineCreateInfo);
    }

    void ForwardRenderPipeline::createSkyboxPassData() {
        RenderAttachment colorAttachment = {.loadOp = LoadOp::Load, .storeOp = StoreOp::Store};
        RenderAttachment depthAttachment = {.loadOp = LoadOp::Load, .storeOp = StoreOp::Store};
        skyboxRenderPass = {};
        skyboxRenderPass.colorAttachments[0] = colorAttachment;
        skyboxRenderPass.colorAttachmentCount = 1;
        skyboxRenderPass.depthAttachment = depthAttachment;
        skyboxRenderPass.hasDepthAttachment = true;

        std::vector<Math::Vec3> skyboxVertices = {{-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f},
                                                  {-0.5f, -0.5f, 0.5f},  {0.5f, -0.5f, 0.5f},  {0.5f, 0.5f, 0.5f},  {-0.5f, 0.5f, 0.5f}};
        std::vector<uint32_t> skyboxIndices = {0, 1, 2, 2, 3, 0, 4, 5, 6, 6, 7, 4, 0, 4, 7, 7, 3, 0, 1, 5, 6, 6, 2, 1, 3, 2, 6, 6, 7, 3, 0, 1, 5, 5, 4, 0};

        Buffer::CreateInfo skyboxVertexBufferCreateInfo = {
            .size = sizeof(Math::Vec3) * skyboxVertices.size(), .usage = BufferUsage::Vertex | BufferUsage::TransferDst, .memoryUsage = MemoryUsage::GPUOnly};
        skyboxVertexBuffer = rhi.createBuffer(skyboxVertexBufferCreateInfo);
        Buffer::CreateInfo skyboxVertexStagingBufferCreateInfo = {
            .size = sizeof(Math::Vec3) * skyboxVertices.size(), .usage = BufferUsage::TransferSrc, .memoryUsage = MemoryUsage::GPUandCPU};
        std::unique_ptr<Buffer> skyboxVertexStagingBuffer = rhi.createBuffer(skyboxVertexStagingBufferCreateInfo);
        skyboxVertexStagingBuffer->setData<Math::Vec3>(skyboxVertices);

        Buffer::CreateInfo skyboxIndexBufferCreateInfo = {
            .size = sizeof(uint32_t) * skyboxIndices.size(), .usage = BufferUsage::Index | BufferUsage::TransferDst, .memoryUsage = MemoryUsage::GPUOnly};
        skyboxIndexBuffer = rhi.createBuffer(skyboxIndexBufferCreateInfo);
        Buffer::CreateInfo skyboxIndexStagingBufferCreateInfo = {
            .size = sizeof(uint32_t) * skyboxIndices.size(), .usage = BufferUsage::TransferSrc, .memoryUsage = MemoryUsage::GPUandCPU};
        std::unique_ptr<Buffer> skyboxIndexStagingBuffer = rhi.createBuffer(skyboxIndexStagingBufferCreateInfo);
        skyboxIndexStagingBuffer->setData<uint32_t>(skyboxIndices);

        auto commandBuffer = rhi.beginSingleTimeCommands();
        commandBuffer->copyBuffer(skyboxVertexStagingBuffer.get(), skyboxVertexBuffer.get(), skyboxVertexBufferCreateInfo.size);
        commandBuffer->copyBuffer(skyboxIndexStagingBuffer.get(), skyboxIndexBuffer.get(), skyboxIndexBufferCreateInfo.size);
        rhi.endSingleTimeCommands(commandBuffer.get());

        Shader* skyboxShader = shaderCache.getBuiltIn("Skybox");

        std::vector<VertexBindingDescription> skyboxVertexBindings = {{.binding = 0, .stride = sizeof(Math::Vec3), .inputRate = VertexInputRate::Vertex}};
        std::vector<VertexAttributeDescription> skyboxVertexAttributes = {
            {.location = 0, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = 0},
        };

        Pipeline::CreateInfo pipelineCreateInfo = {.shader = skyboxShader,
                                                   .vertexBindings = skyboxVertexBindings,
                                                   .vertexAttributes = skyboxVertexAttributes,
                                                   .topology = PrimitiveTopology::TriangleList,
                                                   .polygonMode = PolygonMode::Fill,
                                                   .cullMode = CullMode::Front,
                                                   .frontFaceClockwise = true,
                                                   .enableBlending = false,
                                                   .enableDepthTest = true,
                                                   .enableDepthWrite = false,
                                                   .colorAttachmentFormats = {rhi.getRenderTargetFormat()},
                                                   .depthAttachmentFormat = rhi.getDepthTextureFormat(),
                                                   .resourceLayouts = {globalDataResourceLayout.get()}};
        skyboxPipeline = rhi.createPipeline(pipelineCreateInfo);
    }

    void ForwardRenderPipeline::createWorldGridPassData() {
        RenderAttachment colorAttachment = {.loadOp = LoadOp::Load, .storeOp = StoreOp::Store};
        RenderAttachment depthAttachment = {.loadOp = LoadOp::Load, .storeOp = StoreOp::Store};
        worldGridRenderPass = {};
        worldGridRenderPass.colorAttachments[0] = colorAttachment;
        worldGridRenderPass.colorAttachmentCount = 1;
        worldGridRenderPass.depthAttachment = depthAttachment;
        worldGridRenderPass.hasDepthAttachment = true;

        Shader* worldGridShader = shaderCache.getBuiltIn("WorldGrid");

        Pipeline::CreateInfo pipelineCreateInfo = {.shader = worldGridShader,
                                                   .vertexBindings = {},
                                                   .vertexAttributes = {},
                                                   .topology = PrimitiveTopology::TriangleList,
                                                   .polygonMode = PolygonMode::Fill,
                                                   .cullMode = CullMode::None,
                                                   .frontFaceClockwise = true,
                                                   .enableBlending = true,
                                                   .enableDepthTest = true,
                                                   .enableDepthWrite = false,
                                                   .colorAttachmentFormats = {rhi.getRenderTargetFormat()},
                                                   .depthAttachmentFormat = rhi.getDepthTextureFormat(),
                                                   .resourceLayouts = {globalDataResourceLayout.get()}};
        worldGridPipeline = rhi.createPipeline(pipelineCreateInfo);
    }

    void ForwardRenderPipeline::createGizmosPassData() {
        RenderAttachment colorAttachment = {.loadOp = LoadOp::Load, .storeOp = StoreOp::Store};
        gizmosRenderPass = {};
        gizmosRenderPass.colorAttachments[0] = colorAttachment;
        gizmosRenderPass.colorAttachmentCount = 1;

        gizmosMeshHandle = assetManager.importAsset("BuiltIn.Gizmos.Arrow", "axiom://Packages/Models/Arrow.obj", AssetType::Mesh);
        Shader* gizmosShader = shaderCache.getBuiltIn("Gizmos");

        std::vector<VertexBindingDescription> vertexBindings = {{.binding = 0, .stride = sizeof(MeshVertex), .inputRate = VertexInputRate::Vertex}};
        std::vector<VertexAttributeDescription> vertexAttributes = {
            {.location = 0, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = offsetof(MeshVertex, position)},
            {.location = 1, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = offsetof(MeshVertex, normal)},
            {.location = 2, .binding = 0, .format = Format::R32G32Sfloat, .offset = offsetof(MeshVertex, uv)},
        };

        Pipeline::CreateInfo pipelineCreateInfo = {.shader = gizmosShader,
                                                   .vertexBindings = vertexBindings,
                                                   .vertexAttributes = vertexAttributes,
                                                   .topology = PrimitiveTopology::TriangleList,
                                                   .polygonMode = PolygonMode::Fill,
                                                   .cullMode = CullMode::Back,
                                                   .frontFaceClockwise = true,
                                                   .enableBlending = true,
                                                   .enableDepthTest = false,
                                                   .enableDepthWrite = false,
                                                   .colorAttachmentFormats = {rhi.getRenderTargetFormat()},
                                                   .depthAttachmentFormat = Format::Undefined,
                                                   .resourceLayouts = {globalDataResourceLayout.get()}};
        gizmosPipeline = rhi.createPipeline(pipelineCreateInfo);
    }

    void ForwardRenderPipeline::updateGlobalData(const RenderContext& context, uint32_t viewportIndex) {
        Math::Vec3 lightDirection = Math::normalize(Math::Vec3(-0.4f, -1.0f, -0.3f));
        Math::Vec4 lightColor = Math::Vec4(1.0f, 1.0f, 1.0f, 1.0f);

        if (context.targetScene) {
            auto view = context.targetScene->view<TransformComponent, DirectionalLightComponent>();
            for (const uint32_t entityId : view) {
                const auto& [transform, light] = context.targetScene->getEntity(entityId).getComponents<TransformComponent, DirectionalLightComponent>();
                lightDirection = Math::Mat4::model(Math::Vec3::zero(), transform.rotation, Math::Vec3::one()).getForward();
                lightColor = Math::Vec4(light.color.r() * light.intensity, light.color.g() * light.intensity, light.color.b() * light.intensity, 1.0f);
                break;
            }
        }

        const Math::Vec3 up = std::abs(lightDirection.y()) > 0.99f ? Math::Vec3(0.0f, 0.0f, 1.0f) : Math::Vec3(0.0f, 1.0f, 0.0f);
        const Math::Mat4 lightView = Math::Mat4::lookAt(Math::Vec3::zero(), lightDirection, up);

        const float worldTexelSize = (2.0f * SHADOW_DISTANCE) / static_cast<float>(SHADOW_MAP_SIZE);
        const Math::Vec4 center = lightView * Math::Vec4(context.cameraPosition.x(), context.cameraPosition.y(), context.cameraPosition.z(), 1.0f);
        const float centerX = std::floor(center.x() / worldTexelSize) * worldTexelSize;
        const float centerY = std::floor(center.y() / worldTexelSize) * worldTexelSize;
        const float nearPlane = -center.z() - SHADOW_DISTANCE - SHADOW_CASTER_EXTENSION;
        const float farPlane = -center.z() + SHADOW_DISTANCE;
        const Math::Mat4 lightProjection =
            shadowOrthographic(centerX - SHADOW_DISTANCE, centerX + SHADOW_DISTANCE, centerY - SHADOW_DISTANCE, centerY + SHADOW_DISTANCE, nearPlane, farPlane);

        globalData = {};
        globalData.viewMatrix = context.viewMatrix;
        globalData.projectionMatrix = context.projectionMatrix;
        globalData.cameraPosition = Math::Vec4(context.cameraPosition.x(), context.cameraPosition.y(), context.cameraPosition.z(), 1.0f);
        globalData.mainLightDirection = Math::Vec4(lightDirection.x(), lightDirection.y(), lightDirection.z(), 0.0f);
        globalData.mainLightColor = lightColor;
        globalData.lightViewProjection = lightProjection * lightView;
        globalData.shadowParams = Math::Vec4(SHADOW_DEPTH_BIAS, worldTexelSize * SHADOW_NORMAL_OFFSET_TEXELS, 1.0f / static_cast<float>(SHADOW_MAP_SIZE), 1.0f);
    }

    void ForwardRenderPipeline::collectDrawList(Scene* scene, uint32_t viewportIndex) {
        ViewDrawData& viewData = viewDrawData[viewportIndex];
        viewData.drawList.clear();
        viewData.instanceOffset = totalInstanceCount;

        if (!scene) {
            return;
        }

        auto view = scene->view<TransformComponent, MeshComponent>();
        for (const uint32_t entityId : view) {
            auto& transform = scene->getEntity(entityId).getComponent<TransformComponent>();
            auto& meshRenderer = scene->getEntity(entityId).getComponent<MeshComponent>();

            std::shared_ptr<MaterialAsset> material = assetManager.getAsset<MaterialAsset>(meshRenderer.meterialId);
            if (!material) {
                material = assetManager.getDefaultMaterial();
            }
            std::shared_ptr<MeshAsset> mesh = assetManager.getAsset<MeshAsset>(meshRenderer.meshId);

            if (material && mesh) {
                viewData.drawList.push_back({.model = transform.modelMatrix(), .meshAsset = mesh, .materialAsset = material});
            }
        }

        std::sort(viewData.drawList.begin(), viewData.drawList.end());

        std::vector<Math::Mat4> allTransforms;
        allTransforms.reserve(viewData.drawList.size());
        for (const auto& cmd : viewData.drawList) {
            allTransforms.push_back(cmd.model);
        }

        totalInstanceCount += allTransforms.size();
        AX_CORE_ASSERT(totalInstanceCount < MAX_INSTANCES_PER_FRAME, "Instance buffer overflow!");

        instanceSSBOs[currentFrameIndex]->setData(allTransforms.data(), allTransforms.size() * sizeof(Math::Mat4),
                                                  viewData.instanceOffset * sizeof(Math::Mat4));
    }

    void ForwardRenderPipeline::drawScene(CommandBuffer* commandBuffer, uint32_t viewportIndex, ShaderPass pass, Format colorFormat, Format depthFormat) {
        const ViewDrawData& viewData = viewDrawData[viewportIndex];
        if (viewData.drawList.empty()) {
            return;
        }

        commandBuffer->bindVertexBuffers({assetManager.getGlobalVertexBuffer()});
        commandBuffer->bindIndexBuffer(assetManager.getGlobalIndexBuffer());

        UUID currentShaderUuid = UUID();
        UUID currentMaterial = UUID();
        UUID currentMesh = UUID();
        bool firstShader = true;

        uint32_t batchStartOffset = viewData.instanceOffset;
        uint32_t batchInstanceCount = 0;

        struct PushConstants {
            uint32_t viewportIndex;
            uint32_t instanceIndex;
        };

        auto flushBatch = [&]() {
            if (batchInstanceCount == 0) {
                return;
            }

            std::shared_ptr<MeshAsset> activeMesh = assetManager.getAsset<MeshAsset>(currentMesh);

            PushConstants pc = {.viewportIndex = viewportIndex, .instanceIndex = batchStartOffset};
            commandBuffer->bindPushConstants(&pc, sizeof(PushConstants));
            commandBuffer->drawIndexed(activeMesh->getIndexCount(), batchInstanceCount, activeMesh->getIndexOffset(), activeMesh->getVertexOffset());

            batchStartOffset += batchInstanceCount;
            batchInstanceCount = 0;
        };

        for (const auto& cmd : viewData.drawList) {
            if (cmd.meshAsset->getHandle() != currentMesh || cmd.materialAsset->getHandle() != currentMaterial) {
                flushBatch();
            }

            if (firstShader || cmd.materialAsset->getShader() != currentShaderUuid) {
                firstShader = false;
                currentShaderUuid = cmd.materialAsset->getShader();

                ShaderVariantKey variantKey = {.pass = pass};
                if (pass == ShaderPass::Forward) {
                    variantKey.features |= static_cast<uint32_t>(ShaderFeature::ReceiveShadows);
                }
                Shader* shader = shaderCache.get(currentShaderUuid, variantKey);

                Pipeline::CreateInfo pipelineCreateInfo = {
                    .shader = shader, .vertexBindings = meshVertexBindings(), .vertexAttributes = meshVertexAttributes()};
                pipelineCreateInfo.depthAttachmentFormat = depthFormat;
                if (pass == ShaderPass::Shadow) {
                    pipelineCreateInfo.depthBiasSlope = SHADOW_SLOPE_BIAS;
                    pipelineCreateInfo.resourceLayouts = {globalDataResourceLayout.get(), instanceResourceLayout.get()};
                } else {
                    pipelineCreateInfo.colorAttachmentFormats = {colorFormat};
                    pipelineCreateInfo.resourceLayouts = {globalDataResourceLayout.get(), instanceResourceLayout.get(), textureRegistry.getResourceLayout(),
                                                          lightingResourceLayout.get()};
                }

                commandBuffer->bindPipeline(psoManager.getOrCreatePipeline(pipelineCreateInfo));
                commandBuffer->bindResources({globalDataResourceSets[currentFrameIndex].get(), instanceResourceSets[currentFrameIndex].get()});
                if (pass == ShaderPass::Forward) {
                    commandBuffer->bindResources({lightingResourceSets[currentFrameIndex].get()}, Bindings::LightingSet);
                }
            }

            currentMaterial = cmd.materialAsset->getHandle();
            currentMesh = cmd.meshAsset->getHandle();
            batchInstanceCount++;
        }

        flushBatch();
    }

    void ForwardRenderPipeline::shadowPass(const Texture* shadowMap, CommandBuffer* commandBuffer, uint32_t viewportIndex) {
        shadowRenderPass.depthAttachment.texture = shadowMap;

        commandBuffer->beginRendering(shadowRenderPass);
        commandBuffer->setViewport(0.0f, 0.0f, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
        commandBuffer->setScissor(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
        drawScene(commandBuffer, viewportIndex, ShaderPass::Shadow, Format::Undefined, shadowMap->getFormat());
        commandBuffer->endRendering();
    }

    void ForwardRenderPipeline::opaquePass(const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer, uint32_t viewportIndex) {
        Math::iVec2 renderTargetSize = renderTarget->getSize();
        opaqueRenderPass.colorAttachments[0].texture = renderTarget;
        opaqueRenderPass.width = renderTargetSize.x();
        opaqueRenderPass.height = renderTargetSize.y();
        opaqueRenderPass.depthAttachment.texture = depthTarget;

        commandBuffer->beginRendering(opaqueRenderPass);
        commandBuffer->setViewport(0.0f, 0.0f, renderTargetSize.x(), renderTargetSize.y());
        commandBuffer->setScissor(0, 0, renderTargetSize.x(), renderTargetSize.y());
        drawScene(commandBuffer, viewportIndex, ShaderPass::Forward, renderTarget->getFormat(), depthTarget ? depthTarget->getFormat() : Format::Undefined);
        commandBuffer->endRendering();
    }

    void ForwardRenderPipeline::spritePass(Scene* scene, const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer,
                                           uint32_t viewportIndex) {
        struct alignas(16) SpriteInstance {
            Math::Mat4 modelMatrix;
            Math::Vec4 color;
            uint32_t textureIndex;
            float padding[3];
        };

        std::vector<SpriteInstance> spriteInstances;
        spriteInstances.reserve(1000);

        auto view = scene->view<Sprite2DComponent, TransformComponent>();
        for (const uint32_t id : view) {
            const auto& [sprite, transform] = scene->getEntity(id).getComponents<Sprite2DComponent, TransformComponent>();

            uint32_t texIdx = textureRegistry.getOrRegister(sprite.textureId);

            spriteInstances.push_back({.modelMatrix = transform.modelMatrix(), .color = sprite.color, .textureIndex = texIdx, .padding = {0.0f, 0.0f, 0.0f}});
        }

        if (spriteInstances.empty()) {
            return;
        }

        AX_CORE_ASSERT(spriteInstances.size() < MAX_SPRITE_INSTANCES_PER_FRAME, "Sprite instance buffer overflow!");

        spriteInstanceSSBOs[currentFrameIndex]->setData(spriteInstances.data(), spriteInstances.size() * sizeof(SpriteInstance));

        Math::iVec2 renderTargetSize = renderTarget->getSize();
        spriteRenderPass.width = renderTargetSize.x();
        spriteRenderPass.height = renderTargetSize.y();
        spriteRenderPass.colorAttachments[0].texture = renderTarget;
        spriteRenderPass.depthAttachment.texture = depthTarget;

        commandBuffer->beginRendering(spriteRenderPass);
        commandBuffer->setViewport(0.0f, 0.0f, renderTargetSize.x(), renderTargetSize.y());
        commandBuffer->setScissor(0, 0, renderTargetSize.x(), renderTargetSize.y());

        commandBuffer->bindPipeline(spritePipeline.get());
        commandBuffer->bindVertexBuffers({spriteVertexBuffer.get()});
        commandBuffer->bindIndexBuffer(spriteIndexBuffer.get());

        commandBuffer->bindResources(
            {globalDataResourceSets[currentFrameIndex].get(), spriteInstanceResourceSets[currentFrameIndex].get(), textureRegistry.getResourceSet()});

        struct PushConstants {
            uint32_t viewportIndex;
        } pc{.viewportIndex = viewportIndex};
        commandBuffer->bindPushConstants(&pc, sizeof(PushConstants));

        commandBuffer->drawIndexed(6, static_cast<uint32_t>(spriteInstances.size()), 0, 0, 0);

        commandBuffer->endRendering();
    }

    void ForwardRenderPipeline::skyboxPass(Scene* scene, const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer) {
        Math::iVec2 renderTargetSize = renderTarget->getSize();
        skyboxRenderPass.width = renderTargetSize.x();
        skyboxRenderPass.height = renderTargetSize.y();
        skyboxRenderPass.colorAttachments[0].texture = renderTarget;
        skyboxRenderPass.depthAttachment.texture = depthTarget;

        commandBuffer->beginRendering(skyboxRenderPass);
        commandBuffer->setViewport(0.0f, 0.0f, renderTargetSize.x(), renderTargetSize.y());
        commandBuffer->setScissor(0, 0, renderTargetSize.x(), renderTargetSize.y());
        commandBuffer->bindPipeline(skyboxPipeline.get());
        commandBuffer->bindVertexBuffers({skyboxVertexBuffer.get()});
        commandBuffer->bindIndexBuffer(skyboxIndexBuffer.get());
        commandBuffer->bindResources({globalDataResourceSets[currentFrameIndex].get()});
        commandBuffer->drawIndexed(36, 1);
        commandBuffer->endRendering();
    }

    void ForwardRenderPipeline::worldGridPass(Scene* scene, const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer) {
        Math::iVec2 renderTargetSize = renderTarget->getSize();
        worldGridRenderPass.width = renderTargetSize.x();
        worldGridRenderPass.height = renderTargetSize.y();
        worldGridRenderPass.colorAttachments[0].texture = renderTarget;
        worldGridRenderPass.depthAttachment.texture = depthTarget;

        commandBuffer->beginRendering(worldGridRenderPass);
        commandBuffer->setViewport(0.0f, 0.0f, renderTargetSize.x(), renderTargetSize.y());
        commandBuffer->setScissor(0, 0, renderTargetSize.x(), renderTargetSize.y());
        commandBuffer->bindPipeline(worldGridPipeline.get());
        commandBuffer->bindResources({globalDataResourceSets[currentFrameIndex].get()});
        commandBuffer->draw(6, 1);
        commandBuffer->endRendering();
    }

    void ForwardRenderPipeline::gizmosPass(Scene* scene, const Texture* renderTarget, const Texture* depthTarget, CommandBuffer* commandBuffer,
                                           const Math::Vec3& gizmoPosition) {
        struct PushConstants {
            Math::Mat4 model;
            Math::Vec4 color;
        };

        PushConstants pushConstants = {.model = Math::Mat4::identity(), .color = Color::white()};
        const Math::Vec3 cameraPosition(globalData.cameraPosition.x(), globalData.cameraPosition.y(), globalData.cameraPosition.z());
        float distanceToTheCamera = Math::length(cameraPosition - gizmoPosition);
        float scale = distanceToTheCamera * 0.05f;

        Math::iVec2 renderTargetSize = renderTarget->getSize();
        gizmosRenderPass.colorAttachments[0].texture = renderTarget;
        gizmosRenderPass.width = renderTargetSize.x();
        gizmosRenderPass.height = renderTargetSize.y();

        std::shared_ptr<MeshAsset> gizmosMesh = assetManager.getAsset<MeshAsset>(gizmosMeshHandle);

        commandBuffer->beginRendering(gizmosRenderPass);
        commandBuffer->bindPipeline(gizmosPipeline.get());
        commandBuffer->bindVertexBuffers({assetManager.getGlobalVertexBuffer()});
        commandBuffer->bindIndexBuffer(assetManager.getGlobalIndexBuffer());
        commandBuffer->setViewport(0.0f, 0.0f, renderTargetSize.x(), renderTargetSize.y());
        commandBuffer->setScissor(0, 0, renderTargetSize.x(), renderTargetSize.y());
        commandBuffer->bindResources({globalDataResourceSets[currentFrameIndex].get()});

        // Y axis
        pushConstants.model = Math::Mat4::model(gizmoPosition, Math::Vec3::zero(), Math::Vec3(scale));
        pushConstants.color = Color::green();
        commandBuffer->bindPushConstants(&pushConstants, sizeof(PushConstants));
        commandBuffer->drawIndexed(gizmosMesh->getIndexCount(), 1, gizmosMesh->getIndexOffset(), gizmosMesh->getVertexOffset(), 0);
        // X axis
        pushConstants.model = Math::Mat4::model(gizmoPosition, Math::Vec3(0.0f, 0.0f, Math::PI * -0.5f), Math::Vec3(scale));
        pushConstants.color = Color::red();
        commandBuffer->bindPushConstants(&pushConstants, sizeof(PushConstants));
        commandBuffer->drawIndexed(gizmosMesh->getIndexCount(), 1, gizmosMesh->getIndexOffset(), gizmosMesh->getVertexOffset(), 0);
        // Z axis
        pushConstants.model = Math::Mat4::model(gizmoPosition, Math::Vec3(Math::PI * 0.5f, 0.0f, 0.0f), Math::Vec3(scale));
        pushConstants.color = Color::blue();
        commandBuffer->bindPushConstants(&pushConstants, sizeof(PushConstants));
        commandBuffer->drawIndexed(gizmosMesh->getIndexCount(), 1, gizmosMesh->getIndexOffset(), gizmosMesh->getVertexOffset(), 0);

        commandBuffer->endRendering();
    }

    void ForwardRenderPipeline::injectRenderFeatures(RenderInjectionPoint injectionPoint, RenderGraph& renderGraph, const RenderContext& context) {
        for (const auto& feature : renderFeatures) {
            if (feature->getInjectionPoint() == injectionPoint) {
                feature->injectPasses(renderGraph, context);
            }
        }
    }
} // namespace Axiom

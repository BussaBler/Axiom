#pragma once
#include "MetalCommandBuffer.h"
#include "Renderer/Device.h"

#include <dispatch/dispatch.h>
#include <memory>

namespace Axiom {
    class MetalDevice : public Device {
      public:
        MetalDevice(const CreateInfo& createInfo);
        ~MetalDevice() override;

        std::unique_ptr<SwapChain> createSwapchain(Format imageFormat, uint32_t width, uint32_t height) override;
        std::unique_ptr<Shader> createShader(std::span<const uint32_t> vertexSpirv, std::span<const uint32_t> fragmentSpirv) override;
        std::unique_ptr<Pipeline> createPipeline(const Pipeline::CreateInfo& pipelineCreateInfo) override;
        std::unique_ptr<CommandBuffer> createCommandBuffer() override;
        std::unique_ptr<Buffer> createBuffer(const Buffer::CreateInfo& bufferCreateInfo) override;
        std::unique_ptr<Texture> createTexture(const Texture::CreateInfo& textureCreateInfo) override;
        std::unique_ptr<Sampler> createSampler(const Sampler::CreateInfo& samplerCreateInfo) override;
        std::unique_ptr<ResourceLayout> createResourceLayout(const std::vector<ResourceLayout::BindingCreateInfo>& bindings) override;
        std::unique_ptr<ResourceSet> createResourceSet(const ResourceLayout* resourceLayout) override;
        bool beginFrame(SwapChain* swapChain) override;
        CommandBuffer* getCurrentCommandBuffer() override;
        std::unique_ptr<CommandBuffer> beginSingleTimeCommands() override;
        void endSingleTimeCommands(CommandBuffer* commandBuffer) override;
        void submitCommandBuffers(const std::vector<CommandBuffer*> commandBuffers, SwapChain* swapChain) override;
        void waitIdle() override;
        uint32_t getCurrentFrameIndex() const override { return currentFrameIndex; }

      private:
        MTL::Device* metalDevice = nullptr;
        CA::MetalLayer* metalLayer = nullptr;
        MTL::CommandQueue* commandQueue = nullptr;
        uint32_t maxFramesInFlight = 0;
        uint32_t currentFrameIndex = 0;
        std::vector<std::unique_ptr<MetalCommandBuffer>> commandBuffers;
        dispatch_semaphore_t frameSemaphore;
    };
} // namespace Axiom

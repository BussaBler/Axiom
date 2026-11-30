#include "Viewport.h"

#include "Math/Vec.h"
#include "Renderer/RenderHardwareInterface.h"
#include "Renderer/Texture.h"

#include <utility>

namespace Axiom {
    Viewport::Viewport(RenderHardwareInterface& rhi, Math::uVec2 size) : rhi(rhi), size(size) {
        Texture::CreateInfo colorTargetCreateInfo = {.width = size.x(),
                                                     .height = size.y(),
                                                     .mipLevels = 1,
                                                     .arrayLayers = 1,
                                                     .format = Format::B8G8R8A8Unorm,
                                                     .usage = TextureUsage::ColorAttachment | TextureUsage::Sampled,
                                                     .aspect = TextureAspect::Color,
                                                     .memoryUsage = MemoryUsage::GPUOnly};
        Texture::CreateInfo depthTargetCreateInfo = {.width = size.x(),
                                                     .height = size.y(),
                                                     .mipLevels = 1,
                                                     .arrayLayers = 1,
                                                     .format = Format::D32sFloat,
                                                     .usage = TextureUsage::DepthStencilAttachment,
                                                     .aspect = TextureAspect::Depth,
                                                     .memoryUsage = MemoryUsage::GPUOnly};

        for (size_t i = 0; i < frames.size(); i++) {
            frames[i].color = rhi.createTexture(colorTargetCreateInfo);
            frames[i].depth = rhi.createTexture(depthTargetCreateInfo);
        }
    }

    void Viewport::resize(Math::uVec2 newSize) {
        if (newSize == size || newSize == Math::uVec2::zero()) {
            return;
        }

        Texture::CreateInfo colorTargetCreateInfo = {.width = newSize.x(),
                                                     .height = newSize.y(),
                                                     .mipLevels = 1,
                                                     .arrayLayers = 1,
                                                     .format = Format::B8G8R8A8Unorm,
                                                     .usage = TextureUsage::ColorAttachment | TextureUsage::Sampled,
                                                     .aspect = TextureAspect::Color,
                                                     .memoryUsage = MemoryUsage::GPUOnly};
        Texture::CreateInfo depthTargetCreateInfo = {.width = newSize.x(),
                                                     .height = newSize.y(),
                                                     .mipLevels = 1,
                                                     .arrayLayers = 1,
                                                     .format = Format::D32sFloat,
                                                     .usage = TextureUsage::DepthStencilAttachment,
                                                     .aspect = TextureAspect::Depth,
                                                     .memoryUsage = MemoryUsage::GPUOnly};

        for (size_t i = 0; i < frames.size(); i++) {
            pendingReleases.push_back({std::move(frames[i]), rhi.getFrameNumber() + RenderHardwareInterface::MAX_FRAMES_IN_FLIGHT});
        }

        for (size_t i = 0; i < frames.size(); i++) {
            frames[i].color = rhi.createTexture(colorTargetCreateInfo);
            frames[i].depth = rhi.createTexture(depthTargetCreateInfo);
        }

        size = newSize;
    }

    void Viewport::beginFrame() {
        std::erase_if(pendingReleases, [this](const PendingRelease& p) { return rhi.getFrameNumber() >= p.releaseFrame; });
    }
} // namespace Axiom

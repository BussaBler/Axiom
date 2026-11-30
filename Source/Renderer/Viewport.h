#pragma once

#include "Math/Vec.h"
#include "Renderer/RenderHardwareInterface.h"
#include "Renderer/Texture.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace Axiom {
    class Viewport {
      public:
        Viewport(RenderHardwareInterface& rhi, Math::uVec2 size);
        ~Viewport() = default;

        void resize(Math::uVec2 newSize);
        void beginFrame();

        Texture* getColorTarget(uint32_t frameIndex) const { return frames[frameIndex].color.get(); }
        Texture* getDepthTarget(uint32_t frameIndex) const { return frames[frameIndex].depth.get(); }
        Math::uVec2 getSize() const { return size; }
        float getAspectRatio() const { return size.x() / static_cast<float>(size.y()); }

      private:
        struct Targets {
            std::unique_ptr<Texture> color;
            std::unique_ptr<Texture> depth;
        };

        struct PendingRelease {
            Targets targets;
            uint64_t releaseFrame;
        };

      private:
        RenderHardwareInterface& rhi;
        Math::uVec2 size;
        std::array<Targets, RenderHardwareInterface::MAX_FRAMES_IN_FLIGHT> frames;
        std::vector<PendingRelease> pendingReleases;
    };
} // namespace Axiom

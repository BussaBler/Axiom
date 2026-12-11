#pragma once

#include "Math/AABB.h"
#include "Math/Color.h"
#include "Math/Mat.h"
#include "Math/Vec.h"
#include "Renderer/Buffer.h"
#include "Renderer/CommandBuffer.h"
#include "Renderer/PSOManager.h"
#include "Renderer/Pipeline.h"
#include "Renderer/RenderHardwareInterface.h"
#include "Renderer/RenderPass.h"
#include "Renderer/Shader.h"
#include "Renderer/ShaderCache.h"
#include "Renderer/Texture.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace Axiom {
    class DebugRenderer {
      public:
        enum class DepthMode : uint32_t { Tested = 0, AlwaysOnTop = 1 };

        explicit DebugRenderer(RenderHardwareInterface& rhi, ShaderCache& shaderCache, PSOManager& psoManager);

        void beginFrame();
        void upload();
        void record(CommandBuffer* cmd, const Texture* colorTarget, const Texture* depthTarget, const Math::Mat4& viewProj);

        void line(const Math::Vec3& a, const Math::Vec3& b, const Color& color, float thickness = 2.0f, DepthMode mode = DepthMode::Tested);
        void circle(const Math::Vec3& center, const Math::Vec3& normal, float radius, const Color& color, float thickness = 2.0f,
                    DepthMode mode = DepthMode::Tested, uint32_t segments = 48);
        void quad(const Math::Vec3& center, const Math::Vec3& axisU, const Math::Vec3& axisV, const Color& color, DepthMode mode = DepthMode::Tested);
        void cone(const Math::Vec3& base, const Math::Vec3& tip, float radius, const Color& color, DepthMode mode = DepthMode::Tested,
                  uint32_t segments = 16);
        void cube(const Math::Vec3& center, float halfSize, const Color& color, DepthMode mode = DepthMode::Tested);
        void box(const Math::AABB& bounds, const Math::Mat4& transform, const Color& color, float thickness = 1.0f, DepthMode mode = DepthMode::Tested);

      private:
        static constexpr uint32_t MAX_VERTEX_CAPACITY = 64000;
        static constexpr size_t DEPTH_MODE_COUNT = 2;

        struct LineVertex {
            Math::Vec3 start;
            Math::Vec3 end;
            Color color;
            Math::Vec4 params; // x = along (0 = start, 1 = end), y = side (-1/+1), z = thickness in pixels, w = unused
        };
        struct SolidVertex {
            Math::Vec3 position;
            Color color;
        };
        struct PushConstants {
            Math::Mat4 viewProjection;
            Math::Vec2 viewportSize;
        };
        struct Range {
            uint32_t firstVertex = 0;
            uint32_t vertexCount = 0;
        };
        enum class Kind { Solid, Line };

        void triangle(const Math::Vec3& a, const Math::Vec3& b, const Math::Vec3& c, const Color& color, DepthMode mode);
        Pipeline* getPipeline(Kind kind, DepthMode mode, Format colorFormat, Format depthFormat);

        static constexpr size_t index(DepthMode mode) { return static_cast<size_t>(mode); }
        static void basis(const Math::Vec3& axis, Math::Vec3& u, Math::Vec3& v);
        static Color shade(const Color& color, const Math::Vec3& normal);

      private:
        RenderHardwareInterface& rhi;
        ShaderCache& shaderCache;
        PSOManager& psoManager;

        std::array<std::vector<LineVertex>, DEPTH_MODE_COUNT> lineVertices;
        std::array<std::vector<SolidVertex>, DEPTH_MODE_COUNT> solidVertices;
        std::array<Range, DEPTH_MODE_COUNT> lineRanges;
        std::array<Range, DEPTH_MODE_COUNT> solidRanges;
        std::array<std::unique_ptr<Buffer>, RenderHardwareInterface::MAX_FRAMES_IN_FLIGHT> lineBuffers;
        std::array<std::unique_ptr<Buffer>, RenderHardwareInterface::MAX_FRAMES_IN_FLIGHT> solidBuffers;

        RenderPass renderPass;
        Shader* lineShader = nullptr;
        Shader* solidShader = nullptr;
        VertexBindingDescription lineVertexBinding;
        VertexBindingDescription solidVertexBinding;
        std::vector<VertexAttributeDescription> lineVertexAttributes;
        std::vector<VertexAttributeDescription> solidVertexAttributes;
    };
} // namespace Axiom

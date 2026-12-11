#include "DebugRenderer.h"

#include "Core/Log.h"
#include "Math/AxMath.h"
#include "Math/Mat.h"
#include "Math/Vec.h"
#include "Renderer/Buffer.h"
#include "Renderer/CommandBuffer.h"
#include "Renderer/Pipeline.h"
#include "Renderer/RenderHardwareInterface.h"
#include "Renderer/RenderPass.h"
#include "Renderer/Texture.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace Axiom {
    DebugRenderer::DebugRenderer(RenderHardwareInterface& rhi, ShaderCache& shaderCache, PSOManager& psoManager)
        : rhi(rhi), shaderCache(shaderCache), psoManager(psoManager) {
        Buffer::CreateInfo lineBufferCreateInfo = {
            .size = MAX_VERTEX_CAPACITY * sizeof(LineVertex), .usage = BufferUsage::Vertex, .memoryUsage = MemoryUsage::GPUandCPU};
        Buffer::CreateInfo solidBufferCreateInfo = {
            .size = MAX_VERTEX_CAPACITY * sizeof(SolidVertex), .usage = BufferUsage::Vertex, .memoryUsage = MemoryUsage::GPUandCPU};
        for (uint32_t i = 0; i < RenderHardwareInterface::MAX_FRAMES_IN_FLIGHT; i++) {
            lineBuffers[i] = rhi.createBuffer(lineBufferCreateInfo);
            solidBuffers[i] = rhi.createBuffer(solidBufferCreateInfo);
        }

        renderPass = {};
        renderPass.colorAttachments[0] = {.loadOp = LoadOp::Load, .storeOp = StoreOp::Store};
        renderPass.colorAttachmentCount = 1;
        renderPass.depthAttachment = {.loadOp = LoadOp::Load, .storeOp = StoreOp::DontCare};

        lineShader = shaderCache.getBuiltIn("DebugLine");
        solidShader = shaderCache.getBuiltIn("DebugSolid");

        lineVertexBinding = {.binding = 0, .stride = sizeof(LineVertex), .inputRate = VertexInputRate::Vertex};
        solidVertexBinding = {.binding = 0, .stride = sizeof(SolidVertex), .inputRate = VertexInputRate::Vertex};
        lineVertexAttributes = {
            {.location = 0, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = offsetof(LineVertex, start)},
            {.location = 1, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = offsetof(LineVertex, end)},
            {.location = 2, .binding = 0, .format = Format::R32G32B32A32Sfloat, .offset = offsetof(LineVertex, color)},
            {.location = 3, .binding = 0, .format = Format::R32G32B32A32Sfloat, .offset = offsetof(LineVertex, params)},
        };
        solidVertexAttributes = {
            {.location = 0, .binding = 0, .format = Format::R32G32B32Sfloat, .offset = offsetof(SolidVertex, position)},
            {.location = 1, .binding = 0, .format = Format::R32G32B32A32Sfloat, .offset = offsetof(SolidVertex, color)},
        };

        for (size_t mode = 0; mode < DEPTH_MODE_COUNT; mode++) {
            lineVertices[mode].reserve(4096);
            solidVertices[mode].reserve(4096);
        }
    }

    void DebugRenderer::beginFrame() {
        for (size_t mode = 0; mode < DEPTH_MODE_COUNT; mode++) {
            lineVertices[mode].clear();
            solidVertices[mode].clear();
        }
    }

    void DebugRenderer::upload() {
        const uint32_t frameIndex = rhi.getCurrentFrameIndex();

        auto uploadKind = [](const auto& lists, Buffer& buffer, std::array<Range, DEPTH_MODE_COUNT>& ranges) {
            using Vertex = typename std::decay_t<decltype(lists[0])>::value_type;
            uint32_t offset = 0;
            for (size_t mode = 0; mode < DEPTH_MODE_COUNT; mode++) {
                const uint32_t count = std::min<uint32_t>(static_cast<uint32_t>(lists[mode].size()), MAX_VERTEX_CAPACITY - offset);
                if (count > 0) {
                    buffer.setData(lists[mode].data(), count * sizeof(Vertex), offset * sizeof(Vertex));
                }
                ranges[mode] = {.firstVertex = offset, .vertexCount = count};
                offset += count;
            }
        };

        uploadKind(lineVertices, *lineBuffers[frameIndex], lineRanges);
        uploadKind(solidVertices, *solidBuffers[frameIndex], solidRanges);
    }

    void DebugRenderer::record(CommandBuffer* cmd, const Texture* colorTarget, const Texture* depthTarget, const Math::Mat4& viewProj) {
        bool hasWork = false;
        for (size_t mode = 0; mode < DEPTH_MODE_COUNT; mode++) {
            hasWork |= lineRanges[mode].vertexCount > 0 || solidRanges[mode].vertexCount > 0;
        }
        if (!hasWork || !colorTarget || !lineShader || !solidShader) {
            return;
        }

        const uint32_t frameIndex = rhi.getCurrentFrameIndex();
        const Math::iVec2 targetSize = colorTarget->getSize();
        const Format colorFormat = colorTarget->getFormat();
        const Format depthFormat = depthTarget ? depthTarget->getFormat() : Format::Undefined;

        renderPass.width = targetSize.x();
        renderPass.height = targetSize.y();
        renderPass.colorAttachments[0].texture = colorTarget;
        renderPass.depthAttachment.texture = depthTarget;
        renderPass.hasDepthAttachment = depthTarget != nullptr;

        const PushConstants push = {.viewProjection = viewProj,
                                    .viewportSize = Math::Vec2(static_cast<float>(targetSize.x()), static_cast<float>(targetSize.y()))};

        cmd->beginRendering(renderPass);
        cmd->setViewport(0.0f, 0.0f, targetSize.x(), targetSize.y());
        cmd->setScissor(0, 0, targetSize.x(), targetSize.y());

        auto drawRange = [&](Kind kind, DepthMode mode) {
            const Range& range = kind == Kind::Line ? lineRanges[index(mode)] : solidRanges[index(mode)];
            if (range.vertexCount == 0) {
                return;
            }
            Buffer* buffer = kind == Kind::Line ? lineBuffers[frameIndex].get() : solidBuffers[frameIndex].get();

            cmd->bindPipeline(getPipeline(kind, mode, colorFormat, depthFormat));
            cmd->bindPushConstants(&push, sizeof(PushConstants));
            cmd->bindVertexBuffers({buffer});
            cmd->draw(range.vertexCount, 1, range.firstVertex);
        };

        drawRange(Kind::Solid, DepthMode::Tested);
        drawRange(Kind::Line, DepthMode::Tested);
        drawRange(Kind::Solid, DepthMode::AlwaysOnTop);
        drawRange(Kind::Line, DepthMode::AlwaysOnTop);

        cmd->endRendering();
    }

    Pipeline* DebugRenderer::getPipeline(Kind kind, DepthMode mode, Format colorFormat, Format depthFormat) {
        const bool hasDepth = depthFormat != Format::Undefined;
        Pipeline::CreateInfo createInfo = {
            .shader = kind == Kind::Line ? lineShader : solidShader,
            .vertexBindings = {kind == Kind::Line ? lineVertexBinding : solidVertexBinding},
            .vertexAttributes = kind == Kind::Line ? lineVertexAttributes : solidVertexAttributes,
            .topology = PrimitiveTopology::TriangleList,
            .polygonMode = PolygonMode::Fill,
            .cullMode = CullMode::None,
            .frontFaceClockwise = true,
            .enableBlending = true,
            .enableDepthTest = hasDepth && mode == DepthMode::Tested,
            .enableDepthWrite = false,
            .colorAttachmentFormats = {colorFormat},
            .depthAttachmentFormat = depthFormat,
            .resourceLayouts = {},
        };
        return psoManager.getOrCreatePipeline(createInfo);
    }

    void DebugRenderer::line(const Math::Vec3& a, const Math::Vec3& b, const Color& color, float thickness, DepthMode mode) {
        std::vector<LineVertex>& list = lineVertices[index(mode)];
        if (list.size() + 6 > MAX_VERTEX_CAPACITY) {
            AX_CORE_LOG_WARN_ONCE("DebugRenderer line capacity ({} vertices) exceeded, extra lines are dropped", MAX_VERTEX_CAPACITY);
            return;
        }

        static constexpr std::array<std::array<float, 2>, 6> CORNERS = {{{0.0f, -1.0f}, {0.0f, 1.0f}, {1.0f, -1.0f}, {1.0f, -1.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}}};
        for (const auto& [along, side] : CORNERS) {
            list.push_back(LineVertex{a, b, color, Math::Vec4(along, side, thickness, 0.0f)});
        }
    }

    void DebugRenderer::triangle(const Math::Vec3& a, const Math::Vec3& b, const Math::Vec3& c, const Color& color, DepthMode mode) {
        std::vector<SolidVertex>& list = solidVertices[index(mode)];
        if (list.size() + 3 > MAX_VERTEX_CAPACITY) {
            AX_CORE_LOG_WARN_ONCE("DebugRenderer solid capacity ({} vertices) exceeded, extra shapes are dropped", MAX_VERTEX_CAPACITY);
            return;
        }
        list.push_back(SolidVertex{a, color});
        list.push_back(SolidVertex{b, color});
        list.push_back(SolidVertex{c, color});
    }

    void DebugRenderer::circle(const Math::Vec3& center, const Math::Vec3& normal, float radius, const Color& color, float thickness, DepthMode mode,
                               uint32_t segments) {
        if (segments < 3) {
            return;
        }
        Math::Vec3 u, v;
        basis(normal, u, v);

        const float step = 2.0f * Math::PI / static_cast<float>(segments);
        Math::Vec3 previous = center + u * radius;
        for (uint32_t i = 1; i <= segments; i++) {
            const float angle = step * static_cast<float>(i);
            const Math::Vec3 current = center + (u * Math::cos(angle) + v * Math::sin(angle)) * radius;
            line(previous, current, color, thickness, mode);
            previous = current;
        }
    }

    void DebugRenderer::quad(const Math::Vec3& center, const Math::Vec3& axisU, const Math::Vec3& axisV, const Color& color, DepthMode mode) {
        const Math::Vec3 p0 = center - axisU - axisV;
        const Math::Vec3 p1 = center + axisU - axisV;
        const Math::Vec3 p2 = center + axisU + axisV;
        const Math::Vec3 p3 = center - axisU + axisV;
        triangle(p0, p1, p2, color, mode);
        triangle(p2, p3, p0, color, mode);
    }

    void DebugRenderer::cone(const Math::Vec3& base, const Math::Vec3& tip, float radius, const Color& color, DepthMode mode, uint32_t segments) {
        const Math::Vec3 axisVector = tip - base;
        if (Math::length(axisVector) <= 0.0f || segments < 3) {
            return;
        }
        const Math::Vec3 axis = Math::normalize(axisVector);
        Math::Vec3 u, v;
        basis(axis, u, v);

        const Color capColor = shade(color, axis * -1.0f);
        const float step = 2.0f * Math::PI / static_cast<float>(segments);
        for (uint32_t i = 0; i < segments; i++) {
            const float a0 = step * static_cast<float>(i);
            const float a1 = step * static_cast<float>(i + 1);
            const float aMid = (a0 + a1) * 0.5f;
            const Math::Vec3 p0 = base + (u * Math::cos(a0) + v * Math::sin(a0)) * radius;
            const Math::Vec3 p1 = base + (u * Math::cos(a1) + v * Math::sin(a1)) * radius;
            const Math::Vec3 radial = u * Math::cos(aMid) + v * Math::sin(aMid);

            triangle(p0, p1, tip, shade(color, radial), mode);
            triangle(p1, p0, base, capColor, mode);
        }
    }

    void DebugRenderer::cube(const Math::Vec3& center, float halfSize, const Color& color, DepthMode mode) {
        static const std::array<Math::Vec3, 3> AXES = {Math::Vec3(1.0f, 0.0f, 0.0f), Math::Vec3(0.0f, 1.0f, 0.0f), Math::Vec3(0.0f, 0.0f, 1.0f)};
        for (size_t i = 0; i < 3; i++) {
            const Math::Vec3& normal = AXES[i];
            const Math::Vec3& u = AXES[(i + 1) % 3];
            const Math::Vec3& v = AXES[(i + 2) % 3];
            for (float sign : {1.0f, -1.0f}) {
                const Math::Vec3 faceNormal = normal * sign;
                quad(center + faceNormal * halfSize, u * halfSize, v * halfSize, shade(color, faceNormal), mode);
            }
        }
    }

    void DebugRenderer::box(const Math::AABB& bounds, const Math::Mat4& transform, const Color& color, float thickness, DepthMode mode) {
        std::array<Math::Vec3, 8> corners;
        for (uint32_t i = 0; i < 8; i++) {
            const Math::Vec4 local((i & 1) ? bounds.max.x() : bounds.min.x(), (i & 2) ? bounds.max.y() : bounds.min.y(),
                                   (i & 4) ? bounds.max.z() : bounds.min.z(), 1.0f);
            const Math::Vec4 world = transform * local;
            corners[i] = Math::Vec3(world.x(), world.y(), world.z());
        }

        static constexpr std::array<std::array<uint32_t, 2>, 12> EDGES = {
            {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}}};
        for (const auto& [from, to] : EDGES) {
            line(corners[from], corners[to], color, thickness, mode);
        }
    }

    void DebugRenderer::basis(const Math::Vec3& axis, Math::Vec3& u, Math::Vec3& v) {
        const Math::Vec3 n = Math::normalize(axis);
        const Math::Vec3 helper = Math::abs(n.y()) < 0.99f ? Math::Vec3(0.0f, 1.0f, 0.0f) : Math::Vec3(1.0f, 0.0f, 0.0f);
        u = Math::normalize(Math::cross(n, helper));
        v = Math::cross(n, u);
    }

    Color DebugRenderer::shade(const Color& color, const Math::Vec3& normal) {
        static const Math::Vec3 LIGHT = Math::normalize(Math::Vec3(0.3f, 1.0f, 0.5f));
        const float factor = 0.7f + 0.3f * std::max(Math::dot(Math::normalize(normal), LIGHT), 0.0f);
        return Color(color.r() * factor, color.g() * factor, color.b() * factor, color.a());
    }
} // namespace Axiom

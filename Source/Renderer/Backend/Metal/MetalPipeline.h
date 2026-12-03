#pragma once
#include "MetalUtils.h"
#include "Renderer/Pipeline.h"

namespace Axiom {
    class MetalPipeline : public Pipeline {
      public:
        MetalPipeline(const CreateInfo& createInfo, MTL::Device* device);
        ~MetalPipeline() override;

        inline MTL::RenderPipelineState* getHandle() const { return pipelineState; }
        inline MTL::Winding getFaceWinding() const { return faceWinding; }
        inline MTL::CullMode getCullMode() const { return cullMode; }
        inline MTL::TriangleFillMode getFillMode() const { return fillMode; }
        inline MTL::DepthStencilState* getDepthStencilState() const { return depthStencilState; }
        inline MTL::PrimitiveType getPrimitiveType() const { return primitiveType; }
        inline float getDepthBiasConstant() const { return depthBiasConstant; }
        inline float getDepthBiasSlope() const { return depthBiasSlope; }
        inline float getDepthBiasClamp() const { return depthBiasClamp; }

      private:
        MTL::Device* device;
        MTL::Library* vertexLibrary;
        MTL::Library* fragmentLibrary;
        MTL::RenderPipelineState* pipelineState;
        MTL::Winding faceWinding;
        MTL::CullMode cullMode;
        MTL::TriangleFillMode fillMode;
        MTL::PrimitiveType primitiveType;
        MTL::DepthStencilState* depthStencilState;
        float depthBiasConstant = 0.0f;
        float depthBiasSlope = 0.0f;
        float depthBiasClamp = 0.0f;
    };
} // namespace Axiom

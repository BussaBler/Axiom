#ifndef AX_SHADER_INTEROP_H
#define AX_SHADER_INTEROP_H

#ifdef __cplusplus
#include "Math/Mat.h"
#include "Math/Vec.h"

#include <cstddef>
#include <cstdint>
namespace Axiom::GPU {
    using mat4 = Math::Mat4;
    using vec4 = Math::Vec4;
    using uint = uint32_t;
#define AX_STRUCT(name) struct alignas(16) name
#else
#define AX_STRUCT(name) struct name
#endif

#define AX_GLOBAL_SET 0
#define AX_GLOBAL_VIEW_DATA 0

#define AX_DRAW_SET 1
#define AX_DRAW_INSTANCES 1

#define AX_TEXTURES_SET 2
#define AX_TEXTURES_ARRAY 0
#define AX_TEXTURES_SAMPLERS 1

#define AX_LIGHTING_SET 3
#define AX_LIGHTING_SHADOW_MAP 0
#define AX_LIGHTING_SHADOW_SAMPLER 1

#define AX_MAX_VIEWPORTS 10

    AX_STRUCT(ViewData) {
        mat4 view;
        mat4 projection;
        vec4 cameraPosition;
        vec4 ambientColor;
        vec4 lightDirection;
        vec4 lightColor;
        mat4 lightViewProj;
        vec4 shadowParams;
    };
    AX_STRUCT(MeshInstance) {
        mat4 model;
    };
    struct PushConstants {
        uint viewportIndex;
        uint instanceOffset;
    };

#ifdef __cplusplus
    static_assert(sizeof(Math::Vec4) == 16 && sizeof(Math::Mat4) == 64);
    static_assert(sizeof(ViewData) == 272);
    static_assert(offsetof(ViewData, lightViewProj) == 192);
} // namespace Axiom::GPU
#endif
#undef AX_STRUCT

#endif

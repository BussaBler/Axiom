#type vertex
#version 460
#pragma shader_stage(vertex)

layout(location = 0) in vec3 aStart;
layout(location = 1) in vec3 aEnd;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec4 aParams;

layout(push_constant) uniform DebugPushConstants {
    mat4 viewProjection;
    vec2 viewportSize;
} push;

layout(location = 0) out vec4 vColor;
layout(location = 1) out float vDistance;
layout(location = 2) out float vHalfWidth;

const float AA_PADDING = 1.0;

void clipToNearPlane(inout vec4 a, vec4 b) {
    if (a.z < 0.0 && b.z >= 0.0) {
        float t = a.z / (a.z - b.z);
        a = mix(a, b, t);
    }
}

void main() {
    float along = aParams.x;
    float side = aParams.y;
    float thickness = max(aParams.z, 1.0);

    vec4 clipStart = push.viewProjection * vec4(aStart, 1.0);
    vec4 clipEnd = push.viewProjection * vec4(aEnd, 1.0);

    if (clipStart.z < 0.0 && clipEnd.z < 0.0) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        vColor = vec4(0.0);
        vDistance = 0.0;
        vHalfWidth = 0.0;
        return;
    }
    clipToNearPlane(clipStart, clipEnd);
    clipToNearPlane(clipEnd, clipStart);

    vec2 halfViewport = push.viewportSize * 0.5;
    vec2 screenStart = (clipStart.xy / clipStart.w) * halfViewport;
    vec2 screenEnd = (clipEnd.xy / clipEnd.w) * halfViewport;

    vec2 direction = screenEnd - screenStart;
    float screenLength = length(direction);
    direction = screenLength > 1e-4 ? direction / screenLength : vec2(1.0, 0.0);
    vec2 normal = vec2(-direction.y, direction.x);

    float halfWidth = thickness * 0.5;
    float expandedHalfWidth = halfWidth + AA_PADDING;

    vec2 offsetPixels = normal * side * expandedHalfWidth + direction * (along * 2.0 - 1.0) * halfWidth;

    vec4 clip = along < 0.5 ? clipStart : clipEnd;
    clip.xy += (offsetPixels / halfViewport) * clip.w;
    gl_Position = clip;

    vColor = aColor;
    vDistance = side * expandedHalfWidth;
    vHalfWidth = halfWidth;
}

#type fragment
#version 460
#pragma shader_stage(fragment)

layout(location = 0) in vec4 vColor;
layout(location = 1) in float vDistance;
layout(location = 2) in float vHalfWidth;

layout(location = 0) out vec4 oColor;

void main() {
    float coverage = clamp(vHalfWidth + 0.5 - abs(vDistance), 0.0, 1.0);
    float alpha = vColor.a * coverage;
    if (alpha <= 0.0) {
        discard;
    }
    oColor = vec4(vColor.rgb * alpha, alpha);
}

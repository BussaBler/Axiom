#pragma once

#include "Math/AABB.h"
#include "Math/AxMath.h"
#include "Math/Vec.h"

#include <optional>
#include <utility>

namespace Math {
    struct Ray {
        Vec3 origin;
        Vec3 direction;

        Vec3 at(float t) const { return origin + direction * t; }

        std::optional<float> intersect(const AABB& aabb) {
            float tNear = 0.0f;
            float tFar = INF;
            for (size_t i = 0; i < 3; i++) {
                float invDir = 1 / direction[i];
                float t0 = (aabb.min[i] - origin[i]) * invDir;
                float t1 = (aabb.max[i] - origin[i]) * invDir;
                if (invDir < 0.0f) {
                    std::swap(t0, t1);
                }
                tNear = std::max(tNear, t0);
                tFar = std::min(tFar, t1);
            }
            if (tNear > tFar) {
                return std::nullopt;
            }
            return tNear;
        }
    };
} // namespace Math

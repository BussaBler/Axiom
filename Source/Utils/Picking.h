#pragma once

#include "Asset/AssetManager.h"
#include "Math/Ray.h"
#include "Math/Vec.h"
#include "Scene/Scene.h"

#include <cstdint>
#include <optional>

namespace Axiom {
    struct RaycastHit {
        uint32_t entityId;
        float distance;
        Math::Vec3 point;
    };

    class Picking {
      public:
        static std::optional<RaycastHit> raycast(Scene& scene, AssetManager& assetManager, const Math::Ray& ray);
    };
} // namespace Axiom

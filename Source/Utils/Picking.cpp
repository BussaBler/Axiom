#include "Utils/Picking.h"

#include "Asset/MeshAsset.h"
#include "ECS/Components/MeshComponent.h"
#include "ECS/Components/TransformComponent.h"
#include "ECS/Entity.h"
#include "Math/Mat.h"
#include "Math/Ray.h"
#include "Math/Vec.h"

#include <memory>
#include <optional>

namespace Axiom {
    std::optional<RaycastHit> Picking::raycast(Scene& scene, AssetManager& assetManager, const Math::Ray& ray) {
        auto view = scene.view<MeshComponent, TransformComponent>();

        std::optional<RaycastHit> bestHit = std::nullopt;
        for (const auto& entityId : view) {
            Entity entity = scene.getEntity(entityId);
            const auto& [meshComp, transform] = entity.getComponents<MeshComponent, TransformComponent>();

            std::shared_ptr<MeshAsset> meshAsset = assetManager.getAsset<MeshAsset>(meshComp.meshId);

            if (!meshAsset) {
                continue;
            }

            Math::Mat4 invModel = transform.modelMatrix().inverse();
            Math::Vec3 localOrigin = (invModel * Math::Vec4(ray.origin, 1.0f)).xyz();
            Math::Vec3 localDir = (invModel * Math::Vec4(ray.direction, 0.0f)).xyz();

            Math::Ray localRay = {.origin = localOrigin, .direction = localDir};
            std::optional<float> distance = localRay.intersect(meshAsset->getBounds());

            if (distance) {
                if (!bestHit || distance.value() < bestHit.value().distance) {
                    bestHit = RaycastHit{.entityId = entityId, .distance = distance.value(), .point = ray.at(distance.value())};
                }
            }
        }

        return bestHit;
    }
} // namespace Axiom

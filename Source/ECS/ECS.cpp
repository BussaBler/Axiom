#include "axpch.h"

#include "ECS.h"

#include "Core/Assert.h"
#include "ECS/Entity.h"

#include <cstdint>

namespace Axiom {
    ECS::ECS() {
        for (uint32_t i = 0; i < MAX_ENTITIES; i++) {
            // the + 1 is to avoid using 0 as an index
            availableEntitiesIndices.push_back(i + 1);
            generations[i] = 0;
        }
    }

    Entity ECS::newEntity() {
        AX_CORE_ASSERT(!availableEntitiesIndices.empty(), "No more entities IDs avaible for creation");
        uint32_t entityIndex = availableEntitiesIndices.front();
        const uint32_t slot = entityIndex - 1;
        uint16_t entityGeneration = generations[slot];
        availableEntitiesIndices.pop_front();
        activeEntityCount++;
        uint32_t entityHandle = (static_cast<uint32_t>(entityGeneration) << INDEX_BITS) | entityIndex;
        return Entity(entityHandle, this);
    }

    void ECS::deleteEntity(Entity entity) {
        if (!isAlive(entity.getHandle())) {
            return;
        }
        uint32_t entitySlot = slotOf(entity.getHandle());
        uint32_t entityGeneration = generationOf(entity.getHandle());
        for (uint32_t i = 0; i < MAX_COMPONENTS; i++) {
            if (entitiesComponentSignature[entitySlot].test(i)) {
                componentsArray[i]->onEntityDelete(entitySlot);
            }
        }

        entitiesComponentSignature[entitySlot].reset();
        activeEntityCount--;

        generations[entitySlot] = static_cast<uint16_t>(entityGeneration + 1);
        if (entityGeneration + 1 <= GENERATION_MAX) {
            // the + 1 is to avoid using 0 as an index
            availableEntitiesIndices.push_back(entitySlot + 1);
        }
    }
} // namespace Axiom

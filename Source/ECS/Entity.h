#pragma once

#include "ECS/ECS.h"

#include <cstdint>
#include <tuple>

namespace Axiom {
    class Entity {
      public:
        Entity() : handle(0), ecs(nullptr) {}
        Entity(uint32_t id, ECS* ecs) : handle(id), ecs(ecs) {}
        ~Entity() = default;

        template <typename T> bool hasComponent() { return ecs->hasComponent<T>(handle); }
        template <typename T> void addComponent(T component) { ecs->addComponent<T>(handle, component); }
        template <typename T> T& getComponent() { return ecs->getComponent<T>(handle); }
        template <typename T> const T& getComponent() const { return ecs->getComponent<T>(handle); }
        template <typename... Components> std::tuple<Components&...> getComponents() { return ecs->getComponents<Components...>(handle); }
        template <typename... Components> std::tuple<const Components&...> getComponents() const { return ecs->getComponents<Components...>(handle); }
        template <typename T> void removeComponent() { ecs->removeComponent<T>(handle); }

        inline uint32_t getHandle() const { return handle; }

        operator bool() const { return ecs && ecs->isAlive(handle); }
        bool operator==(const Entity& other) const { return handle == other.handle && ecs == other.ecs; }

      private:
        uint32_t handle;
        ECS* ecs;
    };
} // namespace Axiom

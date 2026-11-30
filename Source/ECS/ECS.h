#pragma once

#include "Core/Assert.h"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <tuple>

namespace Axiom {
    constexpr uint32_t MAX_ENTITIES = 5000;

    class Entity;
    class ECS;
    template <typename First, typename... Rest> class View;

    class IComponentArray {
      public:
        virtual ~IComponentArray() = default;

        virtual void onEntityDelete(uint32_t entityId) = 0;
    };

    template <typename T> class ComponentArray : public IComponentArray {
      public:
        ComponentArray() { sparseEntityToIndex.fill(std::numeric_limits<size_t>::max()); }
        ~ComponentArray() = default;

        void onEntityDelete(uint32_t slot) override {
            if (sparseEntityToIndex[slot] != std::numeric_limits<size_t>::max()) {
                removeData(slot);
            }
        }

        void insertData(uint32_t slot, T component) {
            if (sparseEntityToIndex[slot] != std::numeric_limits<size_t>::max()) {
                componentArray[sparseEntityToIndex[slot]] = component;
                return;
            }
            uint32_t newIndex = size;
            sparseEntityToIndex[slot] = newIndex;
            indexToEntity[newIndex] = slot;
            componentArray[newIndex] = component;
            size++;
        }
        void removeData(uint32_t slot) {
            AX_CORE_ASSERT(sparseEntityToIndex[slot] != std::numeric_limits<size_t>::max(), "Cannot remove non-existent component data from entity");

            size_t removeDataIndex = sparseEntityToIndex[slot];
            size_t indexOfLastElement = size - 1;

            componentArray[removeDataIndex] = componentArray[indexOfLastElement];
            // who the last component belonges to
            uint32_t entityOfLastElement = indexToEntity[indexOfLastElement];
            // update the sparse array so the moved entity points to its new dense index
            sparseEntityToIndex[entityOfLastElement] = removeDataIndex;
            // update the dense reverse-lookup array to reflect the new owner of this slot
            indexToEntity[removeDataIndex] = entityOfLastElement;
            sparseEntityToIndex[slot] = std::numeric_limits<size_t>::max();
            size--;
        }

        T& getData(uint32_t slot) { return componentArray[sparseEntityToIndex[slot]]; }
        const T& getData(uint32_t slot) const { return componentArray[sparseEntityToIndex[slot]]; }
        inline size_t getSize() const { return size; }
        uint32_t getSlotAtDenseIndex(uint32_t index) const { return indexToEntity[index]; }

      private:
        std::array<T, MAX_ENTITIES> componentArray;
        std::array<uint32_t, MAX_ENTITIES> indexToEntity;
        std::array<size_t, MAX_ENTITIES> sparseEntityToIndex;
        size_t size = 0;
    };

    class ECS {
        friend class Entity;
        template <typename First, typename... Rest> friend class View;

      public:
        ECS();
        ~ECS() = default;

        [[nodiscard]] Entity newEntity();
        void deleteEntity(Entity entity);

        template <typename T> inline static uint8_t getComponentId() {
            static uint8_t componentId = getNextComponentId();
            return componentId;
        }
        template <typename T> void registerComponent() {
            uint8_t componentId = getComponentId<T>();
            AX_CORE_ASSERT(componentId < componentsArray.size(), "Cannot register any more components");
            componentsArray[componentId] = std::make_unique<ComponentArray<T>>();
        }

        template <typename T> void addComponent(uint32_t entityHandle, T component) {
            AX_CORE_ASSERT(isAlive(entityHandle), "Entity {} is not alive. Cannot add component to it", entityHandle);
            uint8_t componentId = getComponentId<T>();
            AX_CORE_ASSERT(componentId < componentsArray.size(), "Component out of bounds for this ECS");
            AX_CORE_ASSERT(componentsArray[componentId], "Trying to add unregistered component");

            ComponentArray<T>* pComponentArray = static_cast<ComponentArray<T>*>(componentsArray[componentId].get());
            pComponentArray->insertData(slotOf(entityHandle), component);
            entitiesComponentSignature[slotOf(entityHandle)].set(componentId, true);
        }
        template <typename T> void removeComponent(uint32_t entityHandle) {
            AX_CORE_ASSERT(isAlive(entityHandle), "Entity {} is not alive. Cannot remove component", entityHandle);
            uint8_t componentId = getComponentId<T>();
            AX_CORE_ASSERT(componentId < componentsArray.size(), "Component out of bounds for this ECS");
            AX_CORE_ASSERT(componentsArray[componentId], "Trying to remove unregistered component");

            ComponentArray<T>* pComponentArray = static_cast<ComponentArray<T>*>(componentsArray[componentId].get());
            pComponentArray->removeData(slotOf(entityHandle));
            entitiesComponentSignature[slotOf(entityHandle)].set(componentId, false);
        }
        template <typename T> bool hasComponent(uint32_t entityHandle) {
            if (!isAlive(entityHandle)) {
                return false;
            }
            uint8_t componentId = getComponentId<T>();
            AX_CORE_ASSERT(componentId < componentsArray.size(), "Component out of bounds for this ECS");
            return entitiesComponentSignature[slotOf(entityHandle)].test(componentId);
        }
        template <typename T> T& getComponent(uint32_t entityHandle) {
            AX_CORE_ASSERT(isAlive(entityHandle), "Entity {} is not alive. Cannot get it's data", entityHandle);
            uint8_t componentId = getComponentId<T>();
            AX_CORE_ASSERT(componentId < componentsArray.size(), "Component out of bounds for this ECS");
            AX_CORE_ASSERT(componentsArray[componentId], "Trying to get unregistered component");

            ComponentArray<T>* pComponentArray = static_cast<ComponentArray<T>*>(componentsArray[componentId].get());
            return pComponentArray->getData(slotOf(entityHandle));
        }
        template <typename T> const T& getComponent(uint32_t entityHandle) const {
            AX_CORE_ASSERT(isAlive(entityHandle), "Entity {} is not alive. Cannot get it's data", entityHandle);
            uint8_t componentId = getComponentId<T>();
            AX_CORE_ASSERT(componentId < componentsArray.size(), "Component out of bounds for this ECS");
            AX_CORE_ASSERT(componentsArray[componentId], "Trying to get unregistered component");

            ComponentArray<T>* pComponentArray = static_cast<ComponentArray<T>*>(componentsArray[componentId].get());
            return pComponentArray->getData(slotOf(entityHandle));
        }
        template <typename... Components> std::tuple<Components&...> getComponents(uint32_t entityHandle) {
            return std::tie(getComponent<Components>(entityHandle)...);
        }
        template <typename... Components> std::tuple<const Components&...> getComponents(uint32_t entityHandle) const {
            return std::tie(getComponent<Components>(entityHandle)...);
        }
        template <typename T> ComponentArray<T>* getComponentArray() {
            uint8_t componentId = getComponentId<T>();
            AX_CORE_ASSERT(componentsArray[componentId], "Fetching unregistered component array");
            return static_cast<ComponentArray<T>*>(componentsArray[componentId].get());
        }
        const std::bitset<32>& getComponentSignature(uint32_t entityHandle) const { return entitiesComponentSignature[slotOf(entityHandle)]; }

        template <typename First, typename... Rest> View<First, Rest...> view();

        inline bool isAlive(uint32_t entityHandle) const {
            return entityHandle != 0 && slotOf(entityHandle) < MAX_ENTITIES && generations[slotOf(entityHandle)] == generationOf(entityHandle);
        }

      private:
        inline static uint8_t getNextComponentId() {
            static uint8_t lasId = 0;
            return lasId++;
        }
        inline static uint32_t slotOf(uint32_t entityHandle) { return (entityHandle & INDEX_MASK) - 1; }
        inline static uint32_t generationOf(uint32_t entityHandle) { return entityHandle >> INDEX_BITS; }
        inline uint32_t handleOf(uint32_t slot) const { return static_cast<uint32_t>(generations[slot]) << INDEX_BITS | (slot + 1); }

      private:
        static constexpr uint32_t INDEX_BITS = 20;
        static constexpr uint32_t INDEX_MASK = (1u << INDEX_BITS) - 1;
        static constexpr uint32_t GENERATION_MAX = (1u << (32 - INDEX_BITS)) - 1;
        static constexpr size_t MAX_COMPONENTS = 32;

        uint32_t activeEntityCount = 0;
        std::deque<uint32_t> availableEntitiesIndices;
        std::array<uint16_t, MAX_ENTITIES> generations;
        std::array<std::bitset<32>, MAX_ENTITIES> entitiesComponentSignature;
        std::array<std::unique_ptr<IComponentArray>, MAX_COMPONENTS> componentsArray;
    };

    template <typename First, typename... Rest> class View {
      public:
        View(ECS* ecs) : ecs(ecs) {
            signature.set(ECS::getComponentId<First>());
            ((signature.set(ECS::getComponentId<Rest>())), ...);

            leadArray = ecs->getComponentArray<First>();
        }
        ~View() = default;

        struct Iterator {
            Iterator(ECS* ecs, std::bitset<32> signature, size_t startIndex, ComponentArray<First>* leadArray)
                : ecs(ecs), signature(signature), denseIndex(startIndex), leadArray(leadArray) {
                advanceToValid();
            }

            uint32_t operator*() const { return ecs->handleOf(leadArray->getSlotAtDenseIndex(denseIndex)); }

            Iterator& operator++() {
                denseIndex++;
                advanceToValid();
                return *this;
            }

            bool operator!=(const Iterator& other) const { return denseIndex != other.denseIndex; }

          private:
            ECS* ecs;
            std::bitset<32> signature;
            size_t denseIndex;
            ComponentArray<First>* leadArray;

            void advanceToValid() {
                while (denseIndex < leadArray->getSize()) {
                    const uint32_t slot = leadArray->getSlotAtDenseIndex(denseIndex);
                    if ((ecs->entitiesComponentSignature[slot] & signature) == signature) {
                        break;
                    }
                    denseIndex++;
                }
            }
        };

        size_t size() const { return leadArray->getSize(); }
        Iterator begin() const { return Iterator(ecs, signature, 0, leadArray); }
        Iterator end() const { return Iterator(ecs, signature, leadArray->getSize(), leadArray); }

      private:
        ECS* ecs;
        std::bitset<32> signature;
        ComponentArray<First>* leadArray;
    };

    template <typename First, typename... Rest> inline View<First, Rest...> ECS::view() {
        return View<First, Rest...>(this);
    }
} // namespace Axiom

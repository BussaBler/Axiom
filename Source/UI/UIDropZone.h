#pragma once

#include "UI/UIContainer.h"
#include "UI/UIElement.h"

#include <functional>
#include <memory>
namespace Axiom {
    class UIDropZone : public UIContainer {
      public:
        UIDropZone(std::shared_ptr<UIElement> child, std::function<bool(const DragPayload&)> canAccept, std::function<bool(const DragPayload&)> onDrop);

        bool canAcceptDrop(const DragPayload& payload) override { return canAcceptFn && canAcceptFn(payload); }
        void onDragEnter() override { isDragOver = true; }
        void onDragLeave() override { isDragOver = false; }
        bool onDrop(const DragPayload& payload) override { return onDropFn && onDropFn(payload); }

        void onRender(const UIContext& context, const Math::Rect& scissorRect) override;

      private:
        std::function<bool(const DragPayload&)> canAcceptFn;
        std::function<bool(const DragPayload&)> onDropFn;
        bool isDragOver = false;
    };
} // namespace Axiom

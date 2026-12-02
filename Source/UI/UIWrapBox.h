#pragma once

#include "Math/Vec.h"
#include "UI/UIContainer.h"

namespace Axiom {
    class UIWrapBox : public UIContainer {
      public:
        UIWrapBox(Math::Vec2 cellSize, float spacing) : cellSize(cellSize), spacing(spacing) {}
        ~UIWrapBox() = default;

        UIWrapBox& setCellSize(Math::Vec2 size) {
            cellSize = size;
            invalidateLayout();
            return *this;
        }
        UIWrapBox& setSpacing(float newSpacing) {
            spacing = newSpacing;
            invalidateLayout();
            return *this;
        }

        Math::Vec2 measure(const UIContext& context) override;
        void arrange(const UIContext& context, const Math::Vec2& position, const Math::Vec2& size) override;

      private:
        uint32_t columnsFor(float width) const;

      private:
        Math::Vec2 cellSize;
        float spacing;
        float lastWidth = 0.0f;
    };
} // namespace Axiom

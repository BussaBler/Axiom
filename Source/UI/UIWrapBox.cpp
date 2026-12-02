#include "axpch.h"

#include "UI/UIWrapBox.h"

#include "Math/AxMath.h"
#include "UI/UISlot.h"

#include <algorithm>
#include <cmath>

namespace Axiom {
    uint32_t UIWrapBox::columnsFor(float width) const {
        const float step = cellSize.x() + spacing;
        if (step <= 0.0f) {
            return 1;
        }
        return std::max(1u, static_cast<uint32_t>(std::floor((width + spacing) / step)));
    }

    Math::Vec2 UIWrapBox::measure(const UIContext& context) {
        for (auto& slot : slots) {
            slot.content->measure(context);
        }

        const uint32_t count = static_cast<uint32_t>(slots.size());
        if (count == 0) {
            desiredSize = Math::Vec2(padding.left + padding.right, padding.top + padding.bottom);
            return desiredSize;
        }

        const uint32_t columns = lastWidth > 0.0f ? std::min(count, columnsFor(lastWidth)) : count;
        const uint32_t rows = (count + columns - 1) / columns;

        desiredSize.x() = columns * cellSize.x() + (columns - 1) * spacing;
        desiredSize.y() = rows * cellSize.y() + (rows - 1) * spacing;
        desiredSize += Math::Vec2(padding.left + padding.right, padding.top + padding.bottom);
        return desiredSize;
    }

    void UIWrapBox::arrange(const UIContext& context, const Math::Vec2& position, const Math::Vec2& size) {
        UIElement::arrange(context, position, size);
        const Math::Rect content = getContentRect();

        if (std::abs(content.width() - lastWidth) > 0.5f) {
            lastWidth = content.width();
            invalidateLayout();
        }

        const uint32_t columns = columnsFor(content.width());
        for (size_t i = 0; i < slots.size(); i++) {
            const uint32_t column = static_cast<uint32_t>(i) % columns;
            const uint32_t row = static_cast<uint32_t>(i) / columns;
            const Math::Vec2 cellPos = content.getPos() + Math::Vec2(column * (cellSize.x() + spacing), row * (cellSize.y() + spacing));

            const Math::Rect rect = slots[i].alignInArea(Math::Rect(cellPos, cellSize));
            slots[i].content->arrange(context, rect.getPos(), rect.getSize());
        }
    }
} // namespace Axiom

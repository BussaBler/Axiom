#pragma once

#include "Event/MouseEvent.h"
#include "Math/AxMath.h"
#include "Math/Vec.h"
#include "UI/UIContainer.h"

namespace Axiom {
    class UIScrollBox : public UIContainer {
      public:
        UIScrollBox() = default;
        ~UIScrollBox() = default;

        Math::Vec2 measure(const UIContext& context) override;
        void arrange(const UIContext& context, const Math::Vec2& position, const Math::Vec2& size) override;
        void onRender(const UIContext& context, const Math::Rect& scissorRect) override;

        UIElement* hitTest(Math::Vec2 point) override;
        bool onMouseDown(const MouseButtonPressedEvent& event) override;
        bool onMouseMove(const MouseMovedEvent& event) override;
        bool onMouseUp(const MouseButtonReleasedEvent& event) override;
        bool onScroll(const MouseScrolledEvent& event) override;
        void onHoverChanged(bool hovered) override;

      private:
        void setScrollOffset(float offset);
        static bool rectContains(const Math::Rect& rect, Math::Vec2 point);

      private:
        static constexpr float BAR_WIDTH = 6.0f;
        static constexpr float BAR_MARGIN = 2.0f;
        static constexpr float MIN_THUMB_HEIGHT = 20.0f;
        static constexpr float WHEEL_ROWS_PER_STEP = 3.0f;

        Math::Vec2 scrollOffset = Math::Vec2::zero();

        float contentHeight = 0.0f;
        float viewHeight = 0.0f;
        float maxScroll = 0.0f;
        float rowHeight = 24.0f;
        bool isScrollbarVisible = false;
        Math::Rect trackRect;
        Math::Rect thumbRect;

        bool isThumbHovered = false;
        bool isDraggingThumb = false;
        float grabOffset = 0.0f;
    };
} // namespace Axiom

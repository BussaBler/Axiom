#pragma once

#include "Core/Window.h"
#include "Math/AxMath.h"
#include "Math/Vec.h"
#include "UI/UIContainer.h"
#include "UI/UIElement.h"

#include <memory>

namespace Axiom {
    enum class SplitDirection { Horizontal, Vertical };

    class UISplitView : public UIContainer {
      public:
        explicit UISplitView(SplitDirection direction);
        ~UISplitView() = default;

        UISplitView& setFirst(std::shared_ptr<UIElement> element);
        UISplitView& setSecond(std::shared_ptr<UIElement> element);

        // the given pane (0 = first, 1 = second) keeps `size` pixels when the split view is resized.
        UISplitView& setFixedPane(int paneIndex, float size);
        // both panes scale with the split view and `ratio` is the first pane's share of the space (0..1).
        UISplitView& setRatio(float ratio);
        UISplitView& setMinSizes(float firstMin, float secondMin);
        UISplitView& setHandleThickness(float thickness);

        Math::Vec2 measure(const UIContext& context) override;
        void arrange(const UIContext& context, const Math::Vec2& position, const Math::Vec2& size) override;
        void onRender(const UIContext& context, const Math::Rect& scissorRect) override;

        UIElement* hitTest(Math::Vec2 point) override;
        bool onMouseDown(const MouseButtonPressedEvent& event) override;
        bool onMouseMove(const MouseMovedEvent& event) override;
        bool onMouseUp(const MouseButtonReleasedEvent& event) override;

        CursorType getCursor() const override;

      private:
        enum class SizingMode { Ratio, FixedFirst, FixedSecond };

        float mainAxis(const Math::Vec2& v) const;
        float crossAxis(const Math::Vec2& v) const;
        Math::Vec2 makeVec(float main, float cross) const;

        float clampFirstPane(float first, float available) const;
        bool isOnHandle(Math::Vec2 point) const;

      private:
        SplitDirection direction;
        SizingMode mode = SizingMode::Ratio;

        float handleThickness = 4.0f;
        float ratio = 0.5f;
        float fixedPaneSize = 0.0f;
        float minFirstPaneSize = 0.0f;
        float minSecondPaneSize = 0.0f;

        Math::Rect firstRect;
        Math::Rect secondRect;
        Math::Rect handleRect;
        float availableSpace = 0.0f;
        float currentFirstSize = 0.0f;

        bool isDragging = false;
        float dragStartMouse = 0.0f;
        float dragStartFirstSize = 0.0f;
    };
} // namespace Axiom

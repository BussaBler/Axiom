#include "axpch.h"

#include "UI/UISplitView.h"

#include "Core/Window.h"
#include "Event/KeyCodes.h"
#include "Event/MouseEvent.h"
#include "Math/AxMath.h"
#include "Math/Vec.h"
#include "UI/UIElement.h"
#include "UI/UISlot.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace Axiom {
    UISplitView::UISplitView(SplitDirection direction) : direction(direction) {
        slots.emplace_back(nullptr);
        slots.emplace_back(nullptr);
    }

    UISplitView& UISplitView::setFirst(std::shared_ptr<UIElement> element) {
        if (element) {
            element->setParent(this);
        }
        slots[0].content = std::move(element);
        invalidateLayout();
        return *this;
    }

    UISplitView& UISplitView::setSecond(std::shared_ptr<UIElement> element) {
        if (element) {
            element->setParent(this);
        }
        slots[1].content = std::move(element);
        invalidateLayout();
        return *this;
    }

    UISplitView& UISplitView::setFixedPane(int paneIndex, float size) {
        mode = paneIndex == 0 ? SizingMode::FixedFirst : SizingMode::FixedSecond;
        fixedPaneSize = std::max(0.0f, size);
        invalidateLayout();
        return *this;
    }

    UISplitView& UISplitView::setRatio(float newRatio) {
        mode = SizingMode::Ratio;
        ratio = std::clamp(newRatio, 0.0f, 1.0f);
        invalidateLayout();
        return *this;
    }

    UISplitView& UISplitView::setMinSizes(float firstMin, float secondMin) {
        minFirstPaneSize = std::max(0.0f, firstMin);
        minSecondPaneSize = std::max(0.0f, secondMin);
        invalidateLayout();
        return *this;
    }

    UISplitView& UISplitView::setHandleThickness(float thickness) {
        handleThickness = std::max(1.0f, thickness);
        invalidateLayout();
        return *this;
    }

    float UISplitView::mainAxis(const Math::Vec2& v) const {
        return direction == SplitDirection::Horizontal ? v.x() : v.y();
    }

    float UISplitView::crossAxis(const Math::Vec2& v) const {
        return direction == SplitDirection::Horizontal ? v.y() : v.x();
    }

    Math::Vec2 UISplitView::makeVec(float main, float cross) const {
        return direction == SplitDirection::Horizontal ? Math::Vec2(main, cross) : Math::Vec2(cross, main);
    }

    float UISplitView::clampFirstPane(float first, float available) const {
        const float lowest = minFirstPaneSize;
        const float highest = available - minSecondPaneSize;

        if (highest < lowest) {
            const float totalMin = minFirstPaneSize + minSecondPaneSize;
            return totalMin > 0.0f ? available * (minFirstPaneSize / totalMin) : available * 0.5f;
        }
        return std::clamp(first, lowest, highest);
    }

    bool UISplitView::isOnHandle(Math::Vec2 point) const {
        return point.x() >= handleRect.x() && point.x() <= handleRect.x() + handleRect.width() && point.y() >= handleRect.y() &&
               point.y() <= handleRect.y() + handleRect.height();
    }

    Math::Vec2 UISplitView::measure(const UIContext& context) {
        float maxCross = 0.0f;
        for (const auto& slot : slots) {
            if (!slot.content) {
                continue;
            }
            slot.content->measure(context);
            maxCross = std::max(maxCross, crossAxis(slot.getOuterDesiredSize()));
        }

        desiredSize = makeVec(minFirstPaneSize + handleThickness + minSecondPaneSize, maxCross);
        desiredSize += Math::Vec2(padding.left + padding.right, padding.top + padding.bottom);
        return desiredSize;
    }

    void UISplitView::arrange(const UIContext& context, const Math::Vec2& position, const Math::Vec2& size) {
        UIElement::arrange(context, position, size);
        const Math::Rect content = getContentRect();

        const float mainStart = mainAxis(content.getPos());
        const float crossStart = crossAxis(content.getPos());
        const float crossSize = crossAxis(content.getSize());
        availableSpace = std::max(0.0f, mainAxis(content.getSize()) - handleThickness);

        float first = 0.0f;
        switch (mode) {
        case SizingMode::FixedFirst:
            first = fixedPaneSize;
            break;
        case SizingMode::FixedSecond:
            first = availableSpace - fixedPaneSize;
            break;
        case SizingMode::Ratio:
            first = availableSpace * ratio;
            break;
        }

        first = std::round(clampFirstPane(first, availableSpace));
        const float second = availableSpace - first;
        currentFirstSize = first;

        firstRect = Math::Rect(makeVec(mainStart, crossStart), makeVec(first, crossSize));
        handleRect = Math::Rect(makeVec(mainStart + first, crossStart), makeVec(handleThickness, crossSize));
        secondRect = Math::Rect(makeVec(mainStart + first + handleThickness, crossStart), makeVec(second, crossSize));

        const Math::Rect paneRects[2] = {firstRect, secondRect};
        for (size_t i = 0; i < slots.size(); i++) {
            if (!slots[i].content) {
                continue;
            }
            const Math::Rect rect = slots[i].alignInArea(paneRects[i]);
            slots[i].content->arrange(context, rect.getPos(), rect.getSize());
        }
    }

    void UISplitView::onRender(const UIContext& context, const Math::Rect& scissorRect) {
        const Math::Rect paneRects[2] = {firstRect, secondRect};
        for (size_t i = 0; i < slots.size(); i++) {
            if (!slots[i].content) {
                continue;
            }
            const Math::Rect paneScissor = paneRects[i].getIntersection(scissorRect);
            context.renderer->pushScissorRect(paneScissor, context.layer);
            slots[i].content->onRender(context, paneScissor);
            context.renderer->popScissorRect(context.layer);
        }

        if (isDragging || isHovered) {
            const Color color = isDragging ? context.theme->accentColor : context.theme->controlHoverColor;
            context.renderer->addBasicQuad(handleRect.getPos(), handleRect.getSize(), color, Math::Vec4::zero(), context.layer);
        } else {
            const float lineOffset = std::floor((handleThickness - 1.0f) * 0.5f);
            const Math::Vec2 linePos = handleRect.getPos() + makeVec(lineOffset, 0.0f);
            context.renderer->addBasicQuad(linePos, makeVec(1.0f, crossAxis(handleRect.getSize())), context.theme->headerBackgroundColor, Math::Vec4::zero(),
                                           context.layer);
        }
    }

    UIElement* UISplitView::hitTest(Math::Vec2 point) {
        if (!containsPoint(point)) {
            return nullptr;
        }
        if (isOnHandle(point)) {
            return this;
        }
        for (const auto& slot : slots) {
            if (slot.content) {
                if (UIElement* hit = slot.content->hitTest(point)) {
                    return hit;
                }
            }
        }
        return nullptr;
    }

    bool UISplitView::onMouseDown(const MouseButtonPressedEvent& event) {
        const Math::Vec2 mouse(event.getMouseX(), event.getMouseY());
        if (event.getMouseButton() != KeyCode::LeftButton || !isOnHandle(mouse)) {
            return false;
        }

        isDragging = true;
        dragStartMouse = mainAxis(mouse);
        dragStartFirstSize = currentFirstSize;
        return true;
    }

    bool UISplitView::onMouseMove(const MouseMovedEvent& event) {
        if (!isDragging) {
            return false;
        }

        const float delta = mainAxis(Math::Vec2(event.getMouseX(), event.getMouseY())) - dragStartMouse;
        const float first = clampFirstPane(dragStartFirstSize + delta, availableSpace);

        switch (mode) {
        case SizingMode::FixedFirst:
            fixedPaneSize = first;
            break;
        case SizingMode::FixedSecond:
            fixedPaneSize = availableSpace - first;
            break;
        case SizingMode::Ratio:
            ratio = availableSpace > 0.0f ? first / availableSpace : ratio;
            break;
        }
        invalidateLayout();
        return true;
    }

    bool UISplitView::onMouseUp(const MouseButtonReleasedEvent& event) {
        if (!isDragging) {
            return false;
        }
        isDragging = false;
        return true;
    }

    CursorType UISplitView::getCursor() const {
        switch (direction) {
        case SplitDirection::Horizontal:
            return CursorType::ResizeHorizontal;
        case SplitDirection::Vertical:
            return CursorType::ResizeVertical;
        default:
            return UIElement::getCursor();
        }
    }
} // namespace Axiom

#include "axpch.h"

#include "UIScrollBox.h"

#include "Event/KeyCodes.h"
#include "Event/MouseEvent.h"
#include "Math/AxMath.h"
#include "Math/Vec.h"
#include "UI/UIContainer.h"
#include "UI/UISlot.h"

#include <algorithm>

namespace Axiom {
    Math::Vec2 UIScrollBox::measure(const UIContext& context) {
        desiredSize = Math::Vec2::zero();
        for (auto& slot : slots) {
            slot.content->measure(context);
            const Math::Vec2 outer = slot.getOuterDesiredSize();
            desiredSize.x() = std::max(desiredSize.x(), outer.x());
            desiredSize.y() += outer.y();
        }
        desiredSize += Math::Vec2(padding.left + padding.right, padding.top + padding.bottom);
        return desiredSize;
    }

    void UIScrollBox::arrange(const UIContext& context, const Math::Vec2& position, const Math::Vec2& size) {
        UIElement::arrange(context, position, size);
        const Math::Rect content = getContentRect();
        rowHeight = context.theme->defaultRowHeight;

        contentHeight = desiredSize.y() - padding.top - padding.bottom;
        viewHeight = content.height();
        maxScroll = std::max(0.0f, contentHeight - viewHeight);
        isScrollbarVisible = maxScroll > 0.0f;
        if (!isScrollbarVisible) {
            isDraggingThumb = false;
            isThumbHovered = false;
        }
        scrollOffset.y() = std::clamp(scrollOffset.y(), 0.0f, maxScroll);

        const float barSpace = isScrollbarVisible ? BAR_WIDTH + 2.0f * BAR_MARGIN : 0.0f;
        const float childWidth = std::max(0.0f, content.width() - barSpace);

        float y = content.y() - scrollOffset.y();
        for (auto& slot : slots) {
            const float stripHeight = slot.getOuterDesiredSize().y();
            const Math::Rect strip(Math::Vec2(content.x(), y), Math::Vec2(childWidth, stripHeight));

            const Math::Rect rect = slot.alignInArea(strip);
            slot.content->arrange(context, rect.getPos(), rect.getSize());
            y += stripHeight;
        }

        if (!isScrollbarVisible) {
            trackRect = Math::Rect();
            thumbRect = Math::Rect();
            return;
        }

        const float trackHeight = std::max(0.0f, viewHeight - 2.0f * BAR_MARGIN);
        trackRect =
            Math::Rect(Math::Vec2(content.x() + content.width() - BAR_WIDTH - BAR_MARGIN, content.y() + BAR_MARGIN), Math::Vec2(BAR_WIDTH, trackHeight));

        const float thumbHeight = std::clamp(trackHeight * (viewHeight / contentHeight), std::min(MIN_THUMB_HEIGHT, trackHeight), trackHeight);
        const float thumbTop = trackRect.y() + (trackHeight - thumbHeight) * (scrollOffset.y() / maxScroll);
        thumbRect = Math::Rect(Math::Vec2(trackRect.x(), thumbTop), Math::Vec2(BAR_WIDTH, thumbHeight));
    }

    void UIScrollBox::onRender(const UIContext& context, const Math::Rect& scissorRect) {
        const Math::Rect boxRect(arrangedPosition, arrangedSize);
        const Math::Rect visibleRect = boxRect.getIntersection(scissorRect);
        if (visibleRect.width() <= 0.0f || visibleRect.height() <= 0.0f) {
            return;
        }

        context.renderer->pushScissorRect(visibleRect, context.layer);
        UIContainer::onRender(context, visibleRect);

        if (isScrollbarVisible) {
            const Math::Vec4 radius(BAR_WIDTH * 0.5f);
            if (isThumbHovered || isDraggingThumb) {
                context.renderer->addBasicQuad(trackRect.getPos(), trackRect.getSize(), context.theme->windowBackgroundColor, radius, context.layer);
            }
            const Color thumbColor =
                isDraggingThumb ? context.theme->controlActiveColor : (isThumbHovered ? context.theme->controlHoverColor : context.theme->controlNormalColor);
            context.renderer->addBasicQuad(thumbRect.getPos(), thumbRect.getSize(), thumbColor, radius, context.layer);
        }
        context.renderer->popScissorRect(context.layer);
    }

    UIElement* UIScrollBox::hitTest(Math::Vec2 point) {
        if (!containsPoint(point)) {
            return nullptr;
        }
        if (isScrollbarVisible && rectContains(trackRect, point)) {
            return this;
        }
        for (const auto& slot : slots) {
            if (UIElement* hit = slot.content->hitTest(point)) {
                return hit;
            }
        }
        return this;
    }

    bool UIScrollBox::onMouseDown(const MouseButtonPressedEvent& event) {
        const Math::Vec2 mouse(event.getMouseX(), event.getMouseY());
        if (event.getMouseButton() != KeyCode::LeftButton || !isScrollbarVisible || !rectContains(trackRect, mouse)) {
            return false;
        }

        if (rectContains(thumbRect, mouse)) {
            isDraggingThumb = true;
            grabOffset = mouse.y() - thumbRect.y();
        } else {
            setScrollOffset(scrollOffset.y() + (mouse.y() < thumbRect.y() ? -viewHeight : viewHeight));
        }
        return true;
    }

    bool UIScrollBox::onMouseMove(const MouseMovedEvent& event) {
        const Math::Vec2 mouse(event.getMouseX(), event.getMouseY());

        if (isDraggingThumb) {
            const float usableTrack = trackRect.height() - thumbRect.height();
            if (usableTrack > 0.0f) {
                const float newThumbTop = mouse.y() - grabOffset;
                setScrollOffset((newThumbTop - trackRect.y()) / usableTrack * maxScroll);
            }
            return true;
        }

        isThumbHovered = isScrollbarVisible && rectContains(thumbRect, mouse);
        return false;
    }

    bool UIScrollBox::onMouseUp(const MouseButtonReleasedEvent& event) {
        if (!isDraggingThumb) {
            return false;
        }
        isDraggingThumb = false;
        return true;
    }

    bool UIScrollBox::onScroll(const MouseScrolledEvent& event) {
        if (!isScrollbarVisible) {
            return false;
        }

        const float pixels = event.isPrecise() ? event.getYOffset() : event.getYOffset() * rowHeight * WHEEL_ROWS_PER_STEP;
        const float before = scrollOffset.y();
        setScrollOffset(before - pixels);

        return scrollOffset.y() != before;
    }

    void UIScrollBox::onHoverChanged(bool hovered) {
        UIElement::onHoverChanged(hovered);
        if (!hovered) {
            isThumbHovered = false;
        }
    }

    void UIScrollBox::setScrollOffset(float offset) {
        const float clamped = std::clamp(offset, 0.0f, maxScroll);
        if (clamped != scrollOffset.y()) {
            scrollOffset.y() = clamped;
            invalidateLayout();
        }
    }

    bool UIScrollBox::rectContains(const Math::Rect& rect, Math::Vec2 point) {
        return point.x() >= rect.x() && point.x() <= rect.x() + rect.width() && point.y() >= rect.y() && point.y() <= rect.y() + rect.height();
    }
} // namespace Axiom

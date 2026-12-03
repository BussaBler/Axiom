#include "axpch.h"

#include "UI/UICanvas.h"

#include "Core/Window.h"
#include "Event/ApplicationEvent.h"
#include "Event/Event.h"
#include "Event/KeyEvent.h"
#include "Event/MouseEvent.h"
#include "Math/Vec.h"
#include "UI/UIContainer.h"
#include "UI/UIElement.h"

#include <chrono>
#include <memory>

namespace Axiom {
    namespace {
        template <typename Fn> UIElement* bubble(UIElement* start, Fn&& fn) {
            for (UIElement* element = start; element; element = element->getParent()) {
                if (fn(*element)) {
                    return element;
                }
            }
            return nullptr;
        }
    } // namespace

    Math::Vec2 UICanvas::measure(const UIContext& context) {
        UIContainer::measure(context);
        if (activePopup) {
            activePopup->measure(context);
        }
        return desiredSize;
    }

    void UICanvas::arrange(const UIContext& context, const Math::Vec2& position, const Math::Vec2& size) {
        currentContext = context;
        UIContainer::arrange(context, position, size);
        if (activePopup) {
            activePopup->arrange(context, popupPos, activePopup->getDesiredSize());
        }
    }

    bool UICanvas::onEvent(Event& event) {
        EventDispatcher dispatcher(event);
        dispatcher.dispatch<WindowResizeEvent>([this](const WindowResizeEvent&) {
            invalidateLayout();
            return false;
        });
        dispatcher.dispatch<MouseMovedEvent>([this](const MouseMovedEvent& e) { return handleMouseMove(e); });
        dispatcher.dispatch<MouseButtonPressedEvent>([this](const MouseButtonPressedEvent& e) { return handleMouseDown(e); });
        dispatcher.dispatch<MouseButtonReleasedEvent>([this](const MouseButtonReleasedEvent& e) { return handleMouseUp(e); });
        dispatcher.dispatch<MouseScrolledEvent>(
            [this](const MouseScrolledEvent& e) { return bubble(hovered.lock().get(), [&](UIElement& element) { return element.onScroll(e); }) != nullptr; });
        dispatcher.dispatch<KeyPressedEvent>(
            [this](const KeyPressedEvent& e) { return bubble(focused.lock().get(), [&](UIElement& element) { return element.onKeyDown(e); }) != nullptr; });
        dispatcher.dispatch<KeyTypedEvent>(
            [this](const KeyTypedEvent& e) { return bubble(focused.lock().get(), [&](UIElement& element) { return element.onTextInput(e); }) != nullptr; });
        return event.isHandled();
    }

    void UICanvas::onRender(const UIContext& context, const Math::Rect& scissorRect) {
        UIContainer::onRender(context, scissorRect);
        if (activePopup) {
            UIContext popupContext = context;
            popupContext.layer++;
            context.renderer->pushScissorRect(scissorRect, popupContext.layer);
            activePopup->onRender(popupContext, scissorRect);
            context.renderer->popScissorRect(popupContext.layer);
        }
        if (isDragging) {
            UIContext dragContext = context;
            dragContext.layer += 2;

            const UITheme& theme = *context.theme;
            constexpr float PADDING = 6.0f;
            constexpr float ICON_SIZE = 24.0f;
            constexpr float MAX_LABEL_WIDTH = 200.0f;

            const std::string label = context.renderer->truncateText(currentPayload.label, MAX_LABEL_WIDTH, theme.fontSize);
            const float labelWidth = context.renderer->calculateTextWidth(label, theme.fontSize);
            const float iconWidth = currentPayload.icon ? ICON_SIZE + PADDING : 0.0f;
            const float contentHeight = std::max(currentPayload.icon ? ICON_SIZE : 0.0f, context.renderer->calculateTextHeight(theme.fontSize));
            const Math::Vec2 size(PADDING + iconWidth + labelWidth + PADDING, PADDING + contentHeight + PADDING);

            Math::Vec2 position = lastMousePos + Math::Vec2(12.0f, 12.0f);
            const Math::Vec2 windowEnd = scissorRect.getPos() + scissorRect.getSize();
            if (position.x() + size.x() > windowEnd.x()) {
                position.x() = lastMousePos.x() - 12.0f - size.x();
            }
            if (position.y() + size.y() > windowEnd.y()) {
                position.y() = lastMousePos.y() - 12.0f - size.y();
            }

            context.renderer->pushScissorRect(scissorRect, dragContext.layer);

            Color background = theme.panelBackgroundColor;
            background.a() = 0.92f;
            context.renderer->addBasicQuad(position, size, background, theme.borderRadius, dragContext.layer);

            float x = position.x() + PADDING;
            if (currentPayload.icon) {
                const float iconY = position.y() + (size.y() - ICON_SIZE) * 0.5f;
                context.renderer->addImageQuad(Math::Vec2(x, iconY), Math::Vec2(ICON_SIZE), currentPayload.icon, dragContext.layer);
                x += ICON_SIZE + PADDING;
            }
            const float textY = position.y() + context.renderer->getCenteredTextOffset(size.y(), theme.fontSize);
            context.renderer->addText(label, Math::Vec2(x, textY), theme.fontSize, theme.textPrimary, dragContext.layer);

            context.renderer->popScissorRect(dragContext.layer);
        }
    }

    void UICanvas::openPopup(std::shared_ptr<UIElement> popup, const Math::Vec2& position) {
        activePopup = std::move(popup);
        activePopup->setParent(this);
        popupPos = position;
        invalidateLayout();
    }

    void UICanvas::closePopup() {
        activePopup = nullptr;
        invalidateLayout();
    }

    void UICanvas::updateLayout(const UIContext& context, const Math::Vec2& position, const Math::Vec2& size) {
        if (needsUpdate || lastPos != position || lastSize != size) {
            needsUpdate = false;
            measure(context);
            arrange(context, position, size);
            updateHover(hitTest(lastMousePos));
            lastPos = position;
            lastSize = size;
        }
    }

    bool UICanvas::handleMouseMove(const MouseMovedEvent& e) {
        const Math::Vec2 p(e.getMouseX(), e.getMouseY());
        lastMousePos = p;

        if (isDragging) {
            UIElement* target = bubble(hitTest(p), [&](UIElement& element) { return element.canAcceptDrop(currentPayload); });
            updateDragTarget(target);
            return true;
        }

        updateHover(hitTest(p));

        if (std::shared_ptr<UIElement> target = captured.lock()) {
            if (!dragChecked && Math::distance(lastClickPos, p) >= DRAG_THRESHOLD_DISTANCE) {
                dragChecked = true;
                if (auto payload = target->beginDrag()) {
                    isDragging = true;
                    currentPayload = std::move(*payload);
                    target->onCaptureLost();
                    captured.reset();
                    updateHover(nullptr);
                    UIElement* dragTarget = bubble(hitTest(p), [&](UIElement& element) { return element.canAcceptDrop(currentPayload); });
                    updateDragTarget(dragTarget);
                    return true;
                }
            }
            return target->onMouseMove(e);
        }
        return bubble(hovered.lock().get(), [&](UIElement& element) { return element.onMouseMove(e); }) != nullptr;
    }

    bool UICanvas::handleMouseDown(const MouseButtonPressedEvent& e) {
        const Math::Vec2 p(e.getMouseX(), e.getMouseY());
        if (activePopup && !activePopup->containsPoint(p)) {
            closePopup();
            lastClickTime = {};
            return true;
        }

        dragChecked = false;

        UIElement* target = hitTest(p);
        UIElement* handler = bubble(target, [&](UIElement& el) { return el.onMouseDown(e); });
        captured = handler ? handler->weak_from_this() : std::weak_ptr<UIElement>{};
        setFocus(findFocusable(target));

        UIElement* clickedElement = handler ? handler : target;
        const auto now = std::chrono::steady_clock::now();
        const bool withinTime = now - lastClickTime <= DOUBLE_CLICK_TIME;
        const bool closeEnough = Math::length(p - lastClickPos) <= DOUBLE_CLICK_DISTANCE;
        const bool sameButton = lastPressedMouseButton == e.getMouseButton();
        const bool sameElement = clickedElement && !lastPressedElement.expired() && lastPressedElement.lock().get() == clickedElement;
        const bool isDoubleClick = withinTime && closeEnough && sameButton && sameElement;

        bool handled = handler != nullptr;
        if (isDoubleClick) {
            handled |= bubble(target, [&](UIElement& el) { return el.onDoubleClick(e); }) != nullptr;
            lastClickTime = {};
        } else {
            lastClickTime = now;
        }
        lastClickPos = p;
        lastPressedMouseButton = e.getMouseButton();
        lastPressedElement = clickedElement ? clickedElement->weak_from_this() : std::weak_ptr<UIElement>{};

        return handled;
    }

    bool UICanvas::handleMouseUp(const MouseButtonReleasedEvent& e) {
        if (isDragging) {
            if (auto target = currentDragTarget.lock()) {
                target->onDragLeave();
                target->onDrop(currentPayload);
            }
            currentPayload = {};
            currentDragTarget.reset();
            isDragging = false;
            requestedCursor = CursorType::Arrow;
            updateHover(hitTest(Math::Vec2(e.getMouseX(), e.getMouseY())));
            return true;
        }

        if (auto target = captured.lock()) {
            captured.reset();
            return target->onMouseUp(e);
        }
        return bubble(hitTest({e.getMouseX(), e.getMouseY()}), [&](UIElement& el) { return el.onMouseUp(e); }) != nullptr;
    }

    UIElement* UICanvas::hitTest(Math::Vec2 point) {
        if (activePopup) {
            if (UIElement* hit = activePopup->hitTest(point)) {
                return hit;
            }
        }
        return UIContainer::hitTest(point);
    }

    void UICanvas::updateHover(UIElement* newHovered) {
        std::shared_ptr<UIElement> old = hovered.lock();
        if (old.get() == newHovered) {
            return;
        }
        for (UIElement* e = old.get(); e; e = e->getParent()) {
            e->onHoverChanged(false);
        }
        for (UIElement* e = newHovered; e; e = e->getParent()) {
            e->onHoverChanged(true);
        }
        hovered = newHovered ? newHovered->weak_from_this() : std::weak_ptr<UIElement>{};
    }

    void UICanvas::updateDragTarget(UIElement* target) {
        std::shared_ptr<UIElement> previous = currentDragTarget.lock();

        if (target != previous.get()) {
            if (previous) {
                previous->onDragLeave();
            }
            if (target) {
                target->onDragEnter();
                currentDragTarget = target->weak_from_this();
            } else {
                currentDragTarget.reset();
            }
        }
        requestedCursor = target ? CursorType::Arrow : CursorType::NotAllowed;
    }

    void UICanvas::setFocus(UIElement* element) {
        std::shared_ptr<UIElement> old = focused.lock();
        if (old.get() == element) {
            return;
        }
        if (old) {
            old->onFocusChanged(false);
        }
        focused = element ? element->weak_from_this() : std::weak_ptr<UIElement>{};
        if (element) {
            element->onFocusChanged(true);
        }
    }

    UIElement* UICanvas::findFocusable(UIElement* start) {
        for (UIElement* e = start; e; e = e->getParent()) {
            if (e->isFocusable()) {
                return e;
            }
        }
        return nullptr;
    }
} // namespace Axiom

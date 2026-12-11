#include "UI/UIViewport.h"

#include "Event/KeyCodes.h"
#include "Event/MouseEvent.h"
#include "Math/Vec.h"

namespace Axiom {
    bool UIViewport::onMouseDown(const MouseButtonPressedEvent& event) {
        lastPressedButton = event.getMouseButton();
        lastPressedPos = Math::Vec2(event.getMouseX(), event.getMouseY());
        pressed = true;
        if (onPress) {
            Math::Vec2 uv = (lastPressedPos - arrangedPosition) / arrangedSize;
            onPress(uv, lastPressedButton);
        }
        return true;
    }

    bool UIViewport::onMouseUp(const MouseButtonReleasedEvent& event) {
        KeyCode releaseButton = event.getMouseButton();
        Math::Vec2 releasePos(event.getMouseX(), event.getMouseY());
        pressed = false;

        if (onRelease) {
            Math::Vec2 uv = (releasePos - arrangedPosition) / arrangedSize;
            onRelease(uv, releaseButton);
        }

        if (lastPressedButton == releaseButton && Math::distance(lastPressedPos, releasePos) <= DRAG_THRESHOLD) {
            Math::Vec2 uv = (releasePos - arrangedPosition) / arrangedSize;
            if (onClick) {
                onClick(uv, releaseButton);
            }
        }

        return true;
    }

    bool UIViewport::onMouseMove(const MouseMovedEvent& event) {
        const Math::Vec2 mousePos(event.getMouseX(), event.getMouseY());
        const Math::Vec2 localPos = mousePos - arrangedPosition;
        const Math::Vec2 uv = localPos / arrangedSize;
        if (onDrag && pressed) {
            onDrag(uv);
        } else if (onHover) {
            onHover(uv);
        }

        return true;
    }

    void UIViewport::onHoverChanged(bool hovered) {
        UIImage::onHoverChanged(hovered);
        if (!hovered && onLeave) {
            onLeave();
        }
    }
} // namespace Axiom

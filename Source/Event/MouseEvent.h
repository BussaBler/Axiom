#pragma once
#include "Event.h"
#include "KeyCodes.h"

#include <sstream>

namespace Axiom {
    class MouseMovedEvent : public Event {
      public:
        MouseMovedEvent(float x, float y) : mouseX(x), mouseY(y) {}

        float getMouseX() const { return mouseX; }
        float getMouseY() const { return mouseY; }
        std::string toString() const override {
            std::stringstream ss;
            ss << "MouseMovedEvent: " << mouseX << ", " << mouseY;
            return ss.str();
        }

        EVENT_CLASS_TYPE(MouseMoved)
        EVENT_CLASS_CATEGORY(EventCategory::EventCategoryMouse | EventCategory::EventCategoryApplicationInput)
      private:
        float mouseX, mouseY;
    };

    class MouseScrolledEvent : public Event {
      public:
        // precise = the offsets are in pixels (trackpad); otherwise they are wheel steps.
        MouseScrolledEvent(float xOffset, float yOffset, bool precise = false) : xOffset(xOffset), yOffset(yOffset), precise(precise) {}

        float getXOffset() const { return xOffset; }
        float getYOffset() const { return yOffset; }
        bool isPrecise() const { return precise; }
        std::string toString() const override {
            std::stringstream ss;
            ss << "MouseScrolledEvent: " << xOffset << ", " << yOffset;
            return ss.str();
        }

        EVENT_CLASS_TYPE(MouseScrolled)
        EVENT_CLASS_CATEGORY(EventCategory::EventCategoryMouse | EventCategory::EventCategoryApplicationInput)
      private:
        float xOffset, yOffset;
        bool precise;
    };

    class MouseButtonEvent : public Event {
      public:
        KeyCode getMouseButton() const { return button; }
        float getMouseX() const { return mouseX; }
        float getMouseY() const { return mouseY; }

        EVENT_CLASS_CATEGORY(EventCategory::EventCategoryMouse | EventCategory::EventCategoryApplicationInput)
      protected:
        MouseButtonEvent(KeyCode button, float x, float y) : button(button), mouseX(x), mouseY(y) {}

      protected:
        KeyCode button;
        float mouseX, mouseY;
    };

    class MouseButtonPressedEvent : public MouseButtonEvent {
      public:
        MouseButtonPressedEvent(KeyCode button, float x, float y) : MouseButtonEvent(button, x, y) {}

        std::string toString() const override {
            std::stringstream ss;
            ss << "MouseButtonPressedEvent: " << static_cast<uint32_t>(button);
            return ss.str();
        }

        EVENT_CLASS_TYPE(MouseButtonPressed)
    };

    class MouseButtonReleasedEvent : public MouseButtonEvent {
      public:
        MouseButtonReleasedEvent(KeyCode button, float x, float y) : MouseButtonEvent(button, x, y) {}

        std::string toString() const override {
            std::stringstream ss;
            ss << "MouseButtonReleased: " << static_cast<uint32_t>(button);
            return ss.str();
        }

        EVENT_CLASS_TYPE(MouseButtonReleased)
    };
} // namespace Axiom

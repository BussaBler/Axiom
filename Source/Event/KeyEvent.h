#pragma once
#include "Event.h"
#include "KeyCodes.h"

#include <cstdint>

namespace Axiom {
    class KeyEvent : public Event {
      public:
        KeyCode getKeyCode() const { return keycode; }
        EVENT_CLASS_CATEGORY(EventCategory::EventCategoryKeyboard | EventCategory::EventCategoryApplicationInput)
      protected:
        KeyEvent(KeyCode keycode) : keycode(keycode) {};

      protected:
        KeyCode keycode;
    };

    class KeyPressedEvent : public KeyEvent {
      public:
        KeyPressedEvent(KeyCode keycode, int repeatCount, KeyModifier modifier, bool primary)
            : KeyEvent(keycode), repeatCount(repeatCount), modifier(modifier), hasPrimary(primary) {}

        int getRepeatCount() const { return repeatCount; }
        std::string toString() const override {
            std::stringstream ss;
            ss << "KeyPressedEvent: " << static_cast<uint32_t>(keycode) << " (" << repeatCount << " repeats), with modifier " << static_cast<uint32_t>(modifier)
               << "(" << hasPrimary << ")";
            return ss.str();
        }
        bool hasModifier(KeyModifier mod) const { return (mod & modifier) != KeyModifier::None; }
        bool hasPrimaryModifier() const { return hasPrimary; }
        EVENT_CLASS_TYPE(KeyPressed)
      private:
        int repeatCount;
        KeyModifier modifier;
        bool hasPrimary;
    };

    class KeyReleasedEvent : public KeyEvent {
      public:
        KeyReleasedEvent(KeyCode keycode) : KeyEvent(keycode) {}

        std::string toString() const override {
            std::stringstream ss;
            ss << "KeyReleasedEvent: " << static_cast<uint32_t>(keycode);
            return ss.str();
        }
        EVENT_CLASS_TYPE(KeyReleased)
      private:
    };

    class KeyTypedEvent : public KeyEvent {
      public:
        KeyTypedEvent(char keyChar) : KeyEvent(KeyCode::None), keyChar(keyChar) {}

        std::string toString() const override {
            std::stringstream ss;
            ss << "KeyTypedEvent: " << keyChar;
            return ss.str();
        }
        EVENT_CLASS_TYPE(KeyTyped)

        char getKeyChar() const { return keyChar; }

      private:
        char keyChar;
    };
} // namespace Axiom

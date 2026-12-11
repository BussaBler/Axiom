#pragma once

#include "Event/KeyCodes.h"
#include "Event/MouseEvent.h"
#include "Math/Vec.h"
#include "UI/UIImage.h"
#include <functional>
#include <utility>

namespace Axiom {
    class UIViewport : public UIImage {
        public:
            UIViewport() = default;

            bool onMouseDown(const MouseButtonPressedEvent& event) override;
            bool onMouseUp(const MouseButtonReleasedEvent& event) override;
            bool onMouseMove(const MouseMovedEvent& event) override;
            void onHoverChanged(bool hovered) override;

            void setOnClick(std::function<void(Math::Vec2 uv, KeyCode button)> fn) {onClick = std::move(fn);}
            void setOnHover(std::function<void(Math::Vec2 uv)> fn) {onHover = std::move(fn);}
            void setOnLeave(std::function<void()> fn) {onLeave = std::move(fn);}
            void setOnPress(std::function<void(Math::Vec2 uv, KeyCode button)> fn) {onPress = std::move(fn);}
            void setOnDrag(std::function<void(Math::Vec2 uv)> fn) {onDrag = std::move(fn);}
            void setOnRelease(std::function<void(Math::Vec2 uv, KeyCode button)> fn) {onRelease = std::move(fn);}

        private:
            static constexpr float DRAG_THRESHOLD = 4.0f;

            std::function<void(Math::Vec2 uv, KeyCode button)> onClick;
            std::function<void(Math::Vec2 uv)> onHover;
            std::function<void()> onLeave;
            std::function<void(Math::Vec2 uv, KeyCode button)> onPress;
            std::function<void(Math::Vec2 uv)> onDrag;
            std::function<void(Math::Vec2 uv, KeyCode button)> onRelease;

            Math::Vec2 lastPressedPos = Math::Vec2::zero();
            KeyCode lastPressedButton = KeyCode::None;
            bool pressed = false;
    };
}

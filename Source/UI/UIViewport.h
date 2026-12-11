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

            void setOnClick(std::function<void(Math::Vec2 uv, KeyCode button)> fn) {onClick = std::move(fn);}
            void setOnHover(std::function<void(Math::Vec2 uv)> fn) {onHover = std::move(fn);}

        private:
            static constexpr float DRAG_THRESHOLD = 4.0f;

            std::function<void(Math::Vec2 uv, KeyCode button)> onClick;
            std::function<void(Math::Vec2 uv)> onHover;

            Math::Vec2 lastPressedPos = Math::Vec2::zero();
            KeyCode lastPressedButton = KeyCode::None;
    };
}

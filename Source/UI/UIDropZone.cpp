
#include "UI/UIDropZone.h"

#include "Math/Vec.h"
#include "UI/UIContainer.h"
#include "UI/UISlot.h"

#include <utility>
namespace Axiom {
    UIDropZone::UIDropZone(std::shared_ptr<UIElement> child, std::function<bool(const DragPayload&)> canAccept, std::function<bool(const DragPayload&)> onDrop)
        : canAcceptFn(std::move(canAccept)), onDropFn(std::move(onDrop)) {
        addSlot(std::move(child)).setAlignment(UIAlignment::Fill, UIAlignment::Fill);
    }

    void UIDropZone::onRender(const UIContext& context, const Math::Rect& scissorRect) {
        UIContainer::onRender(context, scissorRect);
        if (!isDragOver) {
            return;
        }

        constexpr float T = 2.0f;
        const Math::Vec2 p = arrangedPosition;
        const Math::Vec2 s = arrangedSize;
        const Color c = context.theme->accentColor;
        context.renderer->addBasicQuad(p, {s.x(), T}, c, Math::Vec4::zero(), context.layer);
        context.renderer->addBasicQuad({p.x(), p.y() + s.y() - T}, {s.x(), T}, c, Math::Vec4::zero(), context.layer);
        context.renderer->addBasicQuad(p, {T, s.y()}, c, Math::Vec4::zero(), context.layer);
        context.renderer->addBasicQuad({p.x() + s.x() - T, p.y()}, {T, s.y()}, c, Math::Vec4::zero(), context.layer);
    }

} // namespace Axiom

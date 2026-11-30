#pragma once

#include "Renderer/Texture.h"
#include "UI/UIElement.h"

namespace Axiom {
    class UIImage : public UIElement {
      public:
        UIImage() = default;
        ~UIImage() = default;

        void onRender(const UIContext &context, const Math::Rect &scissorRect) override;

        UIImage& setTexture(Texture* newImageTex) {
            imageTexture = newImageTex;
            return *this;
        }

        UIImage& setPreserveAspect(bool preserve) {
            preserveAspect = preserve;
            return *this;
        }

      private:
          Texture* imageTexture = nullptr;
          bool preserveAspect = false;
    };
}

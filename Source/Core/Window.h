#pragma once
#include "Event/Event.h"

#include <cstdint>

namespace Axiom {
    struct WindowProps {
        std::string title;
        uint32_t width;
        uint32_t height;

        WindowProps(const std::string& title = "Axiom Engine", uint32_t width = 1280, uint32_t height = 720) : title(title), width(width), height(height) {}
    };

    enum class CursorType { Arrow, IBeam, Hand, ResizeHorizontal, ResizeVertical, NotAllowed };

    class Window {
      public:
        using EventCallback = std::function<void(Event&)>;
        Window() = default;
        virtual ~Window() = default;

        virtual void beginFrame() {};
        virtual void endFrame() {};
        virtual void onUpdate() = 0;
        virtual uint32_t getWidth() const = 0;
        virtual uint32_t getHeight() const = 0;
        virtual uint32_t getFramebufferWidth() const = 0;
        virtual uint32_t getFramebufferHeight() const = 0;

        virtual void setEventCallback(const EventCallback& callback) = 0;
        // TODO: probably remove the v sync functions and just have it as a setting in the renderer or something, not sure yet
        virtual void setVSync(bool enabled) = 0;
        virtual bool isVSync() const = 0;
        virtual void setSize(uint32_t width, uint32_t height) = 0;
        virtual void setCursor(CursorType cursor) = 0;

        virtual void* getNativeWindow() = 0;
        virtual void* getNativeDisplay() const = 0;
        virtual uint32_t getWindowDPI() const = 0;

        static std::unique_ptr<Window> create(const WindowProps& props);

      private:
    };

    struct WindowData {
        using EventCallback = std::function<void(Event&)>;
        std::string title;
        uint32_t width, height;
        uint32_t framebufferWidth, framebufferHeight;
        bool vSync;
        EventCallback eventCallback;
        CursorType cursor = CursorType::Arrow;
    };
} // namespace Axiom

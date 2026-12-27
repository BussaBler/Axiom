#pragma once
#include "Core/Log.h"
#include "Core/Window.h"
#include "Event/ApplicationEvent.h"
#include "Event/KeyEvent.h"
#include "Event/MouseEvent.h"

#include <cstdint>
#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace Axiom {
    class Win32Window : public Window {
      public:
        Win32Window(const WindowProps& props);
        ~Win32Window();

        void onUpdate() override;
        uint32_t getWidth() const override { return data.width; }
        uint32_t getHeight() const override { return data.height; }
        uint32_t getFramebufferWidth() const override { return data.framebufferWidth; }
        uint32_t getFramebufferHeight() const override { return data.framebufferHeight; }

        void setEventCallback(const EventCallback& callback) override { data.eventCallback = callback; }
        void setVSync(bool enabled) override;
        bool isVSync() const override { return data.vSync; }
        void setSize(uint32_t width, uint32_t height) override;
        void setCursor(CursorType cursor) override;

        void* getNativeWindow() override { return window; }
        void* getNativeDisplay() const override { return hInstance; }
        uint32_t getWindowDPI() const override { return GetDpiForWindow(window); }

      private:
        void init(const WindowProps& props);
        void shutdown();
        void processMessages();

        static LRESULT CALLBACK windowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

      private:
        HINSTANCE hInstance;
        HWND window;
        WindowData data;
    };
} // namespace Axiom

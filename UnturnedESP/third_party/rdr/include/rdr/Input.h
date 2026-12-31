#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include "Math.h"

#include <array>
#include <string>

namespace rdr {

class Input {
public:

    void OnMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void Poll(HWND hwnd);

    void NewFrame(float deltaTime);
    void ReleaseAll();

    Vec2 MousePos() const { return m_mousePos; }
    Vec2 MouseDelta() const { return m_mouseDelta; }
    float Wheel() const { return m_wheel; }
    float DeltaTime() const { return m_deltaTime; }

    bool MouseDown(int button) const;
    bool MouseClicked(int button) const;
    bool MouseReleased(int button) const;

    bool KeyDown(int vk) const { return Valid(vk) && m_down[vk]; }
    bool KeyPressed(int vk) const { return Valid(vk) && m_pressed[vk]; }
    bool KeyReleased(int vk) const { return Valid(vk) && m_released[vk]; }

    int AnyKeyPressed() const;
    const std::string& TypedChars() const { return m_chars; }

private:
    static bool Valid(int vk) { return vk > 0 && vk < 256; }
    void SetKey(int vk, bool down);

    Vec2 m_mousePos{-1.0e6f, -1.0e6f};
    Vec2 m_prevMousePos{-1.0e6f, -1.0e6f};
    Vec2 m_mouseDelta;
    float m_wheelAccum = 0.0f;
    float m_wheel = 0.0f;
    float m_deltaTime = 0.0f;
    std::array<bool, 256> m_down{};
    std::array<bool, 256> m_prev{};
    std::array<bool, 256> m_pressLatch{};
    std::array<bool, 256> m_releaseLatch{};
    std::array<bool, 256> m_pressed{};
    std::array<bool, 256> m_released{};
    std::string m_charsAccum;
    std::string m_chars;
};

}

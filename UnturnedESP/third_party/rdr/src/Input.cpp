#include "rdr/Input.h"

#include <windowsx.h>

namespace rdr {

namespace {
constexpr int kMouseVk[5] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
}

void Input::SetKey(int vk, bool down) {
    if (!Valid(vk)) return;
    if (down && !m_down[vk]) m_pressLatch[vk] = true;
    if (!down && m_down[vk]) m_releaseLatch[vk] = true;
    m_down[vk] = down;
}

void Input::OnMessage(HWND, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_MOUSEMOVE:
        m_mousePos = {static_cast<float>(GET_X_LPARAM(lParam)), static_cast<float>(GET_Y_LPARAM(lParam))};
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: SetKey(VK_LBUTTON, true); break;
    case WM_LBUTTONUP: SetKey(VK_LBUTTON, false); break;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK: SetKey(VK_RBUTTON, true); break;
    case WM_RBUTTONUP: SetKey(VK_RBUTTON, false); break;
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK: SetKey(VK_MBUTTON, true); break;
    case WM_MBUTTONUP: SetKey(VK_MBUTTON, false); break;
    case WM_XBUTTONDOWN:
    case WM_XBUTTONDBLCLK: SetKey(GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2, true); break;
    case WM_XBUTTONUP: SetKey(GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2, false); break;
    case WM_MOUSEWHEEL:
        m_wheelAccum += static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / static_cast<float>(WHEEL_DELTA);
        break;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wParam < 256) SetKey(static_cast<int>(wParam), true);
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wParam < 256) SetKey(static_cast<int>(wParam), false);
        break;
    case WM_CHAR:
        if (wParam >= 0x20 && wParam != 0x7F) {
            const wchar_t wc = static_cast<wchar_t>(wParam);
            char utf8[8]{};
            const int n = WideCharToMultiByte(CP_UTF8, 0, &wc, 1, utf8, sizeof(utf8), nullptr, nullptr);
            if (n > 0) m_charsAccum.append(utf8, static_cast<size_t>(n));
        }
        break;
    case WM_KILLFOCUS:
        ReleaseAll();
        break;
    default:
        break;
    }
}

void Input::Poll(HWND hwnd) {
    POINT pt{};
    if (GetCursorPos(&pt) && (!hwnd || ScreenToClient(hwnd, &pt)))
        m_mousePos = {static_cast<float>(pt.x), static_cast<float>(pt.y)};
    for (int vk = 1; vk < 256; ++vk) SetKey(vk, (GetAsyncKeyState(vk) & 0x8000) != 0);
}

void Input::NewFrame(float deltaTime) {
    m_deltaTime = deltaTime;
    for (size_t i = 0; i < 256; ++i) {
        m_pressed[i] = m_pressLatch[i];
        m_released[i] = m_releaseLatch[i];
        m_pressLatch[i] = false;
        m_releaseLatch[i] = false;
    }
    m_prev = m_down;
    m_wheel = m_wheelAccum;
    m_wheelAccum = 0.0f;
    m_mouseDelta = (m_prevMousePos.x > -1.0e5f && m_mousePos.x > -1.0e5f) ? m_mousePos - m_prevMousePos : Vec2{};
    m_prevMousePos = m_mousePos;
    m_chars = std::move(m_charsAccum);
    m_charsAccum.clear();
}

void Input::ReleaseAll() {
    for (int vk = 1; vk < 256; ++vk) SetKey(vk, false);
}

bool Input::MouseDown(int button) const {
    return button >= 0 && button < 5 && m_down[kMouseVk[button]];
}

bool Input::MouseClicked(int button) const {
    return button >= 0 && button < 5 && m_pressed[kMouseVk[button]];
}

bool Input::MouseReleased(int button) const {
    return button >= 0 && button < 5 && m_released[kMouseVk[button]];
}

int Input::AnyKeyPressed() const {
    for (int vk = 1; vk < 256; ++vk)
        if (m_pressed[vk]) return vk;
    return 0;
}

}

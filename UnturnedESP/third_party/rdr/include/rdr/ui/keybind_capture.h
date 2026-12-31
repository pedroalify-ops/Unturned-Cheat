#pragma once

namespace rdr::ui::detail {

class KeybindCapture {
public:
    void Start() { m_phase = Phase::ReleaseInitial; m_pending = 0; }
    void Cancel() { m_phase = Phase::Idle; m_pending = 0; }
    bool Active() const { return m_phase != Phase::Idle; }

    template <typename IsDown, typename IsPressed>
    bool Update(IsDown isDown, IsPressed isPressed, int& value) {
        if (!Active()) return false;

        if (m_phase == Phase::ReleaseInitial) {
            if (!AnyDown(isDown)) m_phase = Phase::Press;
            return false;
        }

        if (isPressed(kEscape)) {
            m_pending = kEscape;
            m_phase = Phase::ReleaseCaptured;
        }

        if (m_phase == Phase::Press) {
            for (int key = 1; key < 256; ++key) {
                if (isPressed(key)) { m_pending = key; break; }
            }
            if (m_pending) m_phase = Phase::ReleaseCaptured;
            return false;
        }

        if (AnyDown(isDown)) return false;
        const int captured = m_pending;
        Cancel();
        if (captured == kEscape) return false;
        const int next = (captured == kBackspace || captured == kDelete) ? 0 : captured;
        const bool changed = value != next;
        value = next;
        return changed;
    }

private:
    enum class Phase { Idle, ReleaseInitial, Press, ReleaseCaptured };
    static constexpr int kEscape = 0x1B;
    static constexpr int kBackspace = 0x08;
    static constexpr int kDelete = 0x2E;

    template <typename IsDown>
    static bool AnyDown(IsDown isDown) {
        for (int key = 1; key < 256; ++key)
            if (isDown(key)) return true;
        return false;
    }

    Phase m_phase = Phase::Idle;
    int m_pending = 0;
};

}

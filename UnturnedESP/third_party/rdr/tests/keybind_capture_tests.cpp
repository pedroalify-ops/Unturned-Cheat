#include "rdr/ui/keybind_capture.h"

#include <array>
#include <cassert>
#include <cstdio>

namespace {

using rdr::ui::detail::KeybindCapture;

struct Keys {
    std::array<bool, 256> down{};
    std::array<bool, 256> pressed{};

    void Press(int key) {
        if (!down[key]) pressed[key] = true;
        down[key] = true;
    }
    void Release(int key) { down[key] = false; }
    bool Step(KeybindCapture& capture, int& value) {
        const bool changed = capture.Update(
            [this](int key) { return down[key]; },
            [this](int key) { return pressed[key]; }, value);
        pressed.fill(false);
        return changed;
    }
};

void Ready(KeybindCapture& capture, Keys& keys, int& value) {
    capture.Start();
    assert(!keys.Step(capture, value));
    assert(capture.Active());
}

void OpeningClickIsIgnored() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    keys.Press(0x01);
    capture.Start();
    assert(!keys.Step(capture, value));
    keys.Release(0x01);
    assert(!keys.Step(capture, value));
    assert(value == 'A' && capture.Active());
    keys.Press('B');
    assert(!keys.Step(capture, value));
    assert(value == 'A');
    keys.Release('B');
    assert(keys.Step(capture, value));
    assert(value == 'B' && !capture.Active());
}

void PreheldKeysAreIgnored() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    keys.Press('C');
    capture.Start();
    assert(!keys.Step(capture, value));
    keys.Release('C');
    assert(!keys.Step(capture, value));
    assert(value == 'A');
    keys.Press('D');
    assert(!keys.Step(capture, value));
    keys.Release('D');
    assert(keys.Step(capture, value));
    assert(value == 'D');
}

void ConfirmationWaitsForEveryRelease() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    Ready(capture, keys, value);
    keys.Press('B');
    assert(!keys.Step(capture, value));
    keys.Press(0x10);
    keys.Release('B');
    assert(!keys.Step(capture, value));
    assert(value == 'A' && capture.Active());
    keys.Release(0x10);
    assert(keys.Step(capture, value));
    assert(value == 'B' && !capture.Active());
}

void MouseBindingsWaitForRelease() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    Ready(capture, keys, value);
    keys.Press(0x02);
    assert(!keys.Step(capture, value));
    assert(value == 'A' && capture.Active());
    keys.Release(0x02);
    assert(keys.Step(capture, value));
    assert(value == 0x02 && !capture.Active());
}

void EscapeCancelsWithoutClearing() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    Ready(capture, keys, value);
    keys.Press(0x1B);
    assert(!keys.Step(capture, value));
    assert(capture.Active());
    keys.Release(0x1B);
    assert(!keys.Step(capture, value));
    assert(value == 'A' && !capture.Active());
}

void ClearKeysWaitForRelease() {
    for (const int clearKey : {0x08, 0x2E}) {
        KeybindCapture capture;
        Keys keys;
        int value = 'A';
        Ready(capture, keys, value);
        keys.Press(clearKey);
        assert(!keys.Step(capture, value));
        assert(value == 'A' && capture.Active());
        keys.Release(clearKey);
        assert(keys.Step(capture, value));
        assert(value == 0 && !capture.Active());
    }
}

void QuickTapIsCaptured() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    Ready(capture, keys, value);
    keys.Press('B');
    keys.Release('B');
    assert(!keys.Step(capture, value));
    assert(value == 'A' && capture.Active());
    assert(keys.Step(capture, value));
    assert(value == 'B' && !capture.Active());
}

void SameBindingDoesNotReportChange() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    Ready(capture, keys, value);
    keys.Press('A');
    assert(!keys.Step(capture, value));
    keys.Release('A');
    assert(!keys.Step(capture, value));
    assert(value == 'A' && !capture.Active());
}

void CancelDiscardsPendingInput() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    Ready(capture, keys, value);
    keys.Press('B');
    assert(!keys.Step(capture, value));
    capture.Cancel();
    keys.Release('B');
    assert(!keys.Step(capture, value));
    assert(value == 'A' && !capture.Active());
}

void EscapeWinsOverSimultaneousClick() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    Ready(capture, keys, value);
    keys.Press(0x01);
    keys.Press(0x1B);
    assert(!keys.Step(capture, value));
    keys.Release(0x01);
    keys.Release(0x1B);
    assert(!keys.Step(capture, value));
    assert(value == 'A' && !capture.Active());
}

void EscapeDiscardsAnAlreadyPressedKey() {
    KeybindCapture capture;
    Keys keys;
    int value = 'A';
    Ready(capture, keys, value);
    keys.Press('B');
    assert(!keys.Step(capture, value));
    keys.Press(0x1B);
    assert(!keys.Step(capture, value));
    keys.Release('B');
    keys.Release(0x1B);
    assert(!keys.Step(capture, value));
    assert(value == 'A' && !capture.Active());
}

}

int main() {
    OpeningClickIsIgnored();
    PreheldKeysAreIgnored();
    ConfirmationWaitsForEveryRelease();
    MouseBindingsWaitForRelease();
    EscapeCancelsWithoutClearing();
    ClearKeysWaitForRelease();
    QuickTapIsCaptured();
    SameBindingDoesNotReportChange();
    CancelDiscardsPendingInput();
    EscapeWinsOverSimultaneousClick();
    EscapeDiscardsAnAlreadyPressedKey();
    std::puts("keybind capture: 11 tests passed");
}

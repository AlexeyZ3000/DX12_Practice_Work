#pragma once

#include <Windows.h>
#include <array>
#include <cstdint>

struct MousePoint {
    int x = 0;
    int y = 0;
};

class InputDevice {
public:
    InputDevice() = default;

    void handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    void resetFrameDeltas();

    bool isKeyDown(std::uint8_t key) const;
    void addPressedKey(std::uint8_t key);
    void removePressedKey(std::uint8_t key);
    void clearKeys();

    MousePoint getMousePosition() const { return mousePosition_; }
    MousePoint getMouseOffset() const { return mouseOffset_; }
    int getMouseWheelDelta() const { return mouseWheelDelta_; }

private:
    void onKeyDown(std::uint8_t key);
    void onKeyUp(std::uint8_t key);
    void onMouseMove(int x, int y);
    void onMouseWheel(int delta);

    std::array<bool, 256> keys_{};
    MousePoint mousePosition_{};
    MousePoint mouseOffset_{};
    int mouseWheelDelta_ = 0;
    bool hasMousePos_ = false;
};

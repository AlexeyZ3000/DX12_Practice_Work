#include "InputDevice.hpp"
#include <windowsx.h>

void InputDevice::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wParam < keys_.size()) {
            onKeyDown(static_cast<std::uint8_t>(wParam));
        }
        break;

    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wParam < keys_.size()) {
            onKeyUp(static_cast<std::uint8_t>(wParam));
        }
        break;

    case WM_LBUTTONDOWN:
        onKeyDown(VK_LBUTTON);
        break;
    case WM_LBUTTONUP:
        onKeyUp(VK_LBUTTON);
        break;

    case WM_RBUTTONDOWN:
        onKeyDown(VK_RBUTTON);
        break;
    case WM_RBUTTONUP:
        onKeyUp(VK_RBUTTON);
        break;

    case WM_MBUTTONDOWN:
        onKeyDown(VK_MBUTTON);
        break;
    case WM_MBUTTONUP:
        onKeyUp(VK_MBUTTON);
        break;

    case WM_MOUSEMOVE:
        onMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        break;

    case WM_MOUSEWHEEL:
        onMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
        break;

    case WM_KILLFOCUS:
        clearKeys();
        hasMousePos_ = false;
        break;

    default:
        break;
    }
}

void InputDevice::resetFrameDeltas() {
    mouseOffset_ = { 0, 0 };
    mouseWheelDelta_ = 0;
}

bool InputDevice::isKeyDown(std::uint8_t key) const {
    return keys_[key];
}

void InputDevice::addPressedKey(std::uint8_t key) {
    keys_[key] = true;
}

void InputDevice::removePressedKey(std::uint8_t key) {
    keys_[key] = false;
}

void InputDevice::clearKeys() {
    keys_.fill(false);
}

void InputDevice::onKeyDown(std::uint8_t key) {
    addPressedKey(key);
}

void InputDevice::onKeyUp(std::uint8_t key) {
    removePressedKey(key);
}

void InputDevice::onMouseMove(int x, int y) {
    if (hasMousePos_) {
        mouseOffset_.x += x - mousePosition_.x;
        mouseOffset_.y += y - mousePosition_.y;
    }
    mousePosition_.x = x;
    mousePosition_.y = y;
    hasMousePos_ = true;
}

void InputDevice::onMouseWheel(int delta) {
    mouseWheelDelta_ += delta;
}

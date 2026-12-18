#pragma once

#include <Windows.h>
#include <cstddef>
#include <utility>

#include "InputDevice.hpp"

class Window {
public:
	Window() = default;
	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	bool create(HINSTANCE instance, int showCommand);
	void SetInput_(InputDevice* input);
	HWND getHandle() const { return hwnd_; }
	std::pair<size_t, size_t> getClientSize() const;

private:
	static constexpr wchar_t WINDOW_CLASS[] = L"OurWindowClass";

	InputDevice* input_ = nullptr;

	static LRESULT CALLBACK winProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

	HWND hwnd_ = nullptr;
};
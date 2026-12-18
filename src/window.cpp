#include "window.hpp"

bool Window::create(HINSTANCE instance, int showCommand) {
	WNDCLASSW windowClass{};
	windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
	windowClass.hInstance = instance;
	windowClass.lpszClassName = WINDOW_CLASS;
	windowClass.lpfnWndProc = winProc;

	if (!RegisterClassW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
		return false;
	}

	hwnd_ = CreateWindowExW(
		0,
		WINDOW_CLASS,
		L"Title",
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		1280,
		720,
		nullptr,
		nullptr,
		instance,
		this // прокидываем указатель на текущий объект Window
	);
	if (!hwnd_) {
		return false;
	}

	ShowWindow(hwnd_, showCommand);
	return true;
}

LRESULT CALLBACK Window::winProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
	Window* self = nullptr;

	if (message == WM_NCCREATE) {
		auto* createStruct = reinterpret_cast<CREATESTRUCTW*>(lparam);
		self = static_cast<Window*>(createStruct->lpCreateParams);
		SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
	}
	else {
		self = reinterpret_cast<Window*>(GetWindowLongPtrW(window, GWLP_USERDATA));
	}

	if (self && self->input_) {
		self->input_->handleMessage(message, wparam, lparam);
	}

	switch (message) {
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(window, message, wparam, lparam);
}

std::pair<size_t, size_t> Window::getClientSize() const {
	RECT rect{};
	if (!hwnd_ || !GetClientRect(hwnd_, &rect)) {
		return { 0, 0 };
	}
	return {
		static_cast<size_t>(rect.right - rect.left),
		static_cast<size_t>(rect.bottom - rect.top)
	};
}

void Window::SetInput_(InputDevice* input) {
	input_ = input;
}

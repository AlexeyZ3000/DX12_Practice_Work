#include "application.hpp"

#include <stdexcept>

int Application::run(HINSTANCE instance) {
	if (!window_.create(instance, SW_SHOWNORMAL)) {
		throw std::runtime_error("Failed to create window");
	}

	auto size = window_.getClientSize();
	renderer_.init(window_.getHandle(), size.first, size.second);

	MSG message{};
	bool running = true;
	while (running) {
		while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
			if (message.message == WM_QUIT) {
				running = false;
				break;
			}
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}

		if (running) {
			renderer_.render();
		}
	}

	renderer_.waitForGPU();
	return static_cast<int>(message.wParam);
}
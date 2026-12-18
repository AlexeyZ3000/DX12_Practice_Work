#include "application.hpp"

#include <stdexcept>
#include <string>

int Application::run(HINSTANCE instance) {
	window_.SetInput_(&input_); // замени на setInput, если переименовал метод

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
			if (input_.isKeyDown(VK_ESCAPE)) {
				PostQuitMessage(0);
			}

			// Временная проверка мыши и клавиатуры в заголовке окна
			auto pos = input_.getMousePosition();
			std::wstring title = L"Mouse: " + std::to_wstring(pos.x) + L", " + std::to_wstring(pos.y);
			if (input_.isKeyDown('W')) {
				title += L" [W]";
			}
			SetWindowTextW(window_.getHandle(), title.c_str());

			renderer_.render();
			input_.resetFrameDeltas();
		}
	}

	renderer_.waitForGPU();
	return static_cast<int>(message.wParam);
}

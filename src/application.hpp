#pragma once

#include "window.hpp"
#include "renderer.hpp"

#include <Windows.h>

class Application {
public:
	Application() = default;
	Application(const Application&) = delete;
	Application& operator=(const Application&) = delete;

	int run(HINSTANCE instance);

private:
	Window window_;
	Renderer renderer_;
};
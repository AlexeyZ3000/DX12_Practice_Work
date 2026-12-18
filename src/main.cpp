#include "application.hpp"

#include <Windows.h>
#include <exception>
#include <iostream>

int main() {
	HINSTANCE instance = GetModuleHandleW(nullptr);
	Application application;

	try {
		return application.run(instance);
	}
	catch (const std::exception& err) {
		std::cerr << "Error: " << err.what() << std::endl;
		MessageBoxA(nullptr, err.what(), "FAIL", MB_OK | MB_ICONERROR);
		return 1;
	}
	catch (...) {
		std::cerr << "Unexpected error occurred." << std::endl;
		MessageBoxA(nullptr, "Unexpected error occurred.", "FAIL", MB_OK | MB_ICONERROR);
		return 1;
	}
}
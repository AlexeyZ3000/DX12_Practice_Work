cmake_minimum_required(VERSION 3.20)
project(my_engine)

add_executable(
	my_engine
    	src/main.cpp
    	src/window.hpp
    	src/window.cpp
    	src/application.hpp
    	src/application.cpp
    	src/renderer.hpp
    	src/renderer.cpp
    	src/triangle_pass.hpp
    	src/triangle_pass.cpp
        src/constant_buffer.hpp
	src/InputDevice.hpp
	src/InputDevice.cpp
)

target_compile_features(my_engine PRIVATE cxx_std_20)

target_compile_definitions(my_engine PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(my_engine PRIVATE user32 d3d12 dxgi d3dcompiler)

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT my_engine)

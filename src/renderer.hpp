#pragma once

#include "triangle_pass.hpp"

#include <Windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <cstddef>
#include <utility>

class Renderer {
public:
	Renderer() = default;
	~Renderer();

	Renderer(const Renderer&) = delete;
	Renderer& operator=(const Renderer&) = delete;

	void init(HWND hwnd, size_t width, size_t height);
	void render();
	void waitForGPU();

private:
	static constexpr UINT NUM_BUFFERS = 2;

	Microsoft::WRL::ComPtr<ID3D12Device> device_;
	Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
	Microsoft::WRL::ComPtr<IDXGISwapChain3> swapChain_;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtvHeap_;
	UINT rtvStride_ = 0;
	std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, NUM_BUFFERS> buffers_;

	std::pair<size_t, size_t> size_{ 0, 0 };

	Microsoft::WRL::ComPtr<ID3D12CommandAllocator> cmdAllocator_;
	Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmdList_;
	Microsoft::WRL::ComPtr<ID3D12Fence> fence_;
	HANDLE fenceEvent_ = nullptr;
	UINT64 nextFenceValue_ = 1;

	TrianglePass trianglePass_;
};
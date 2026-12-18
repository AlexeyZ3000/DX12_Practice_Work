#include "renderer.hpp"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>

using Microsoft::WRL::ComPtr;

namespace {

	void check(HRESULT res, const char* operation) {
		if (SUCCEEDED(res)) {
			return;
		}
		char status[32];
		sprintf_s(status, "(HRESULT 0x%08lX)", static_cast<unsigned long>(res));

		throw std::runtime_error(std::string(operation) + " failed " + status);
	}

	bool enableDebugLayers() {
#if defined(_DEBUG)
		ComPtr<ID3D12Debug> debug;
		if (FAILED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)))) {
			return false;
		}
		debug->EnableDebugLayer();
		return true;
#else
		return false;
#endif
	}

} // namespace

Renderer::~Renderer() {
	if (queue_ && fence_ && fenceEvent_) {
		try {
			waitForGPU();
		}
		catch (...) {
		}
	}
	if (fenceEvent_) {
		CloseHandle(fenceEvent_);
		fenceEvent_ = nullptr;
	}
}

void Renderer::init(HWND hwnd, size_t width, size_t height) {
	bool debugLayersEnabled = enableDebugLayers();
	std::cout << "Debug layers " << (debugLayersEnabled ? "enabled" : "disabled") << std::endl;

	ComPtr<IDXGIFactory6> factory;
	UINT factoryFlags = debugLayersEnabled ? DXGI_CREATE_FACTORY_DEBUG : 0;
	check(CreateDXGIFactory2(factoryFlags, IID_PPV_ARGS(&factory)), "CreateDXGIFactory2");

	ComPtr<IDXGIAdapter> adapter;
	check(
		factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)),
		"EnumAdapterByGpuPreference"
	);

	DXGI_ADAPTER_DESC description{};
	check(adapter->GetDesc(&description), "GetDesc");
	std::wcout << L"Selected Adapter: " << description.Description << std::endl;

	check(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_)), "D3D12CreateDevice");

	D3D12_COMMAND_QUEUE_DESC queueDesc{};
	queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	check(device_->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&queue_)), "CreateCommandQueue");

	check(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&cmdAllocator_)), "CreateCommandAllocator");
	check(
		device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, cmdAllocator_.Get(), nullptr, IID_PPV_ARGS(&cmdList_)),
		"CreateCommandList"
	);
	check(cmdList_->Close(), "Initial cmdList Close");

	check(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)), "CreateFence");

	fenceEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	if (!fenceEvent_) {
		check(HRESULT_FROM_WIN32(GetLastError()), "CreateEventW");
	}

	DXGI_SWAP_CHAIN_DESC1 swapChainDesc{};
	swapChainDesc.Width = static_cast<UINT>(width);
	swapChainDesc.Height = static_cast<UINT>(height);
	swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.BufferCount = NUM_BUFFERS;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

	ComPtr<IDXGISwapChain1> swapchain;
	check(
		factory->CreateSwapChainForHwnd(queue_.Get(), hwnd, &swapChainDesc, nullptr, nullptr, &swapchain),
		"CreateSwapChainForHwnd"
	);
	check(swapchain.As(&swapChain_), "Query IDXGISwapChain3");

	D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
	heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	heapDesc.NumDescriptors = NUM_BUFFERS;
	check(device_->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&rtvHeap_)), "CreateDescriptorHeap");

	rtvStride_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	D3D12_CPU_DESCRIPTOR_HANDLE descHandle = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
	for (UINT i = 0; i < NUM_BUFFERS; i++) {
		check(swapChain_->GetBuffer(i, IID_PPV_ARGS(&buffers_[i])), "SwapChain GetBuffer");
		device_->CreateRenderTargetView(buffers_[i].Get(), nullptr, descHandle);
		descHandle.ptr += rtvStride_;
	}

	size_ = { width, height };
	trianglePass_.init(device_.Get(), swapChainDesc.Format);
}

void Renderer::render() {
	check(cmdAllocator_->Reset(), "Reset cmdAllocator");
	check(cmdList_->Reset(cmdAllocator_.Get(), nullptr), "Reset cmdList");

	UINT bbIndex = swapChain_->GetCurrentBackBufferIndex();
	ID3D12Resource* backBuffer = buffers_[bbIndex].Get();
	auto rtvHandle = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
	rtvHandle.ptr += static_cast<size_t>(bbIndex) * rtvStride_; // сдвиг на нужный бекбуфер 

	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = backBuffer;
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
	cmdList_->ResourceBarrier(1, &barrier);

	static float timer = 0.0f;
	timer += 0.016f;
	float clearColor[4]{
		0.0f,
		std::sin(timer) * 0.5f + 0.5f,
		std::cos(timer) * 0.5f + 0.5f,
		1.0f
	};
	cmdList_->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);

	D3D12_VIEWPORT viewport{}; // перевод координат шейдера в пиксели окна
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width = static_cast<float>(size_.first);
	viewport.Height = static_cast<float>(size_.second);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	cmdList_->RSSetViewports(1, &viewport);

	D3D12_RECT scissor{}; 
	scissor.left = 0;
	scissor.top = 0;
	scissor.right = static_cast<LONG>(size_.first);
	scissor.bottom = static_cast<LONG>(size_.second);
	cmdList_->RSSetScissorRects(1, &scissor);

	cmdList_->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);
	trianglePass_.recordCmd(cmdList_.Get(), timer);

	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	cmdList_->ResourceBarrier(1, &barrier);

	check(cmdList_->Close(), "cmdList Close");

	ID3D12CommandList* lists[]{ cmdList_.Get() };
	queue_->ExecuteCommandLists(1, lists);

	check(swapChain_->Present(1, 0), "Present");

	waitForGPU();
}

void Renderer::waitForGPU() {
	UINT64 value = nextFenceValue_++;
	check(queue_->Signal(fence_.Get(), value), "Queue Signal");
	if (fence_->GetCompletedValue() < value) {
		check(fence_->SetEventOnCompletion(value, fenceEvent_), "SetEventOnCompletion");
		WaitForSingleObject(fenceEvent_, INFINITE);
	}
}
#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <cstdio>

template <typename T>

class ConstantBuffer {
public:
	ConstantBuffer() = default;
	~ConstantBuffer() {
		if (resource_ && mappedData_) {
			resource_->Unmap(0, nullptr);
			mappedData_ = nullptr;
		
		}
	}
	ConstantBuffer(const ConstantBuffer&) = delete;
	ConstantBuffer& operator=(const ConstantBuffer&) = delete;

	void init(ID3D12Device* device) {
		constexpr UINT64 alignedSize = (sizeof(T) + 255ull) & ~255ull;

		D3D12_HEAP_PROPERTIES heapProps{};
		heapProps.Type = D3D12_HEAP_TYPE_UPLOAD;
		heapProps.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
		heapProps.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;

		D3D12_RESOURCE_DESC resourceDesc{};
		resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
		resourceDesc.Width = alignedSize;
		resourceDesc.Height = 1;
		resourceDesc.DepthOrArraySize = 1;
		resourceDesc.MipLevels = 1;
		resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
		resourceDesc.SampleDesc.Count = 1;
		resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
		resourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;
	
		HRESULT res = device->CreateCommittedResource(
			&heapProps,
			D3D12_HEAP_FLAG_NONE,
			&resourceDesc,
			D3D12_RESOURCE_STATE_GENERIC_READ,
			nullptr,
			IID_PPV_ARGS(&resource_)
		);
		if (FAILED(res)) {
			char status[32];
			sprintf_s(status, "(HRESULT 0x%08lX)", static_cast<unsigned long>(res));
			throw std::runtime_error(std::string("CreateCommittedResource (CB) failed ") + status);
		}

		// Постоянный маппинг: readRange = {0, 0} говорит драйверу, что CPU не будет читать
		D3D12_RANGE readRange{ 0, 0 };
		res = resource_->Map(0, &readRange, reinterpret_cast<void**>(&mappedData_));
		if (FAILED(res)) {
			throw std::runtime_error("ConstantBuffer Map failed");
		}
	}

	void update(const T& data) {
		std::memcpy(mappedData_, &data, sizeof(T));
	}

	D3D12_GPU_VIRTUAL_ADDRESS getGPUAddress() const {
		return resource_->GetGPUVirtualAddress();
	}

private:
	Microsoft::WRL::ComPtr<ID3D12Resource> resource_;
	std::uint8_t* mappedData_ = nullptr;
};
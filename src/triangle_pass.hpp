#pragma once

#include "constant_buffer.hpp"

#include <DirectXMath.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <cstdint>

struct FrameConstants {
	DirectX::XMFLOAT4X4 world;
	DirectX::XMFLOAT4X4 viewProj;
	DirectX::XMFLOAT4 lightPos;
	DirectX::XMFLOAT4 cameraPos;
	DirectX::XMFLOAT4 objectColor;
	DirectX::XMFLOAT4 lightColor; // rgb = цвет света, w = степень блика (shininess)
};

class TrianglePass {
public:
	TrianglePass() = default;
	TrianglePass(const TrianglePass&) = delete;
	TrianglePass& operator=(const TrianglePass&) = delete;

	void init(ID3D12Device* device, DXGI_FORMAT format);
	void recordCmd(ID3D12GraphicsCommandList* cmdList, float elapsed);

private:
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState_;

	Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer_;
	ConstantBuffer<FrameConstants> constantBuffer_;

	D3D12_VERTEX_BUFFER_VIEW vbView_{};
	D3D12_INDEX_BUFFER_VIEW ibView_{};
	std::uint32_t indexCount_ = 0;
};

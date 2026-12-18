#pragma once

#include <wrl/client.h>
#include <d3d12.h>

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
};
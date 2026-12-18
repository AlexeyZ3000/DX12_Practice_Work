#include "triangle_pass.hpp"

#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

using Microsoft::WRL::ComPtr;

namespace {
	const char shaderSource[] = R"(
cbuffer TimeBuffer : register(b0)
{
	float time;
};

struct VertexInput
{
	uint vertexId : SV_VertexID;
};

struct VertexOutput
{
	float4 position : SV_Position;
	float3 color : COLOR;
};

VertexOutput vs_main(VertexInput input)
{
	float2 pos[3] = {
		float2(0.0, 1.0),
		float2(1.0, -1.0),
		float2(-1.0, -1.0)
	};

	float3 color[3] = {
		float3(1.0, 0.0, 0.0),
		float3(0.0, 1.0, 0.0),
		float3(0.0, 0.0, 1.0)
	};

	VertexOutput output;
	output.position = float4(pos[input.vertexId], 0.0, 1.0);
	output.color = color[input.vertexId];

	return output;
}

float4 ps_main(VertexOutput input) : SV_Target
{
	return float4(input.color, 1.0);
}
)";

	void check(HRESULT res, const char* operation, ID3DBlob* diagnostic = nullptr) {
		if (SUCCEEDED(res)) {
			return;
		}
		char status[32];
		sprintf_s(status, "(HRESULT 0x%08lX)", static_cast<unsigned long>(res));

		std::string message = std::string(operation) + " failed " + status;
		if (diagnostic && diagnostic->GetBufferSize()) {
			message += "\n";
			message += static_cast<const char*>(diagnostic->GetBufferPointer());
		}
		throw std::runtime_error(message);
	}

	ComPtr<ID3DBlob> compileShader(const char* entryPoint, const char* target) {
		UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#ifdef _DEBUG
		flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

		ComPtr<ID3DBlob> shader;
		ComPtr<ID3DBlob> diagnostic;
		HRESULT res = D3DCompile(
			shaderSource,
			std::strlen(shaderSource),
			"shader.hlsl",
			nullptr,
			nullptr,
			entryPoint,
			target,
			flags,
			0,
			&shader,
			&diagnostic
		);
		check(res, "D3DCompile", diagnostic.Get());

		if (diagnostic && diagnostic->GetBufferSize()) {
			std::cerr << static_cast<const char*>(diagnostic->GetBufferPointer()) << std::endl;
		}
		return shader;
	}

} // namespace

void TrianglePass::init(ID3D12Device* device, DXGI_FORMAT format) {
	ComPtr<ID3DBlob> vertexShader = compileShader("vs_main", "vs_5_0");
	ComPtr<ID3DBlob> pixelShader = compileShader("ps_main", "ps_5_0");

	D3D12_ROOT_PARAMETER parameter{};
	parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
	parameter.Constants.ShaderRegister = 0;
	parameter.Constants.RegisterSpace = 0;
	parameter.Constants.Num32BitValues = 1;
	parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	D3D12_ROOT_SIGNATURE_DESC signatureDesc{};
	signatureDesc.NumParameters = 1;
	signatureDesc.pParameters = &parameter;
	signatureDesc.NumStaticSamplers = 0;
	signatureDesc.pStaticSamplers = nullptr;
	signatureDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

	ComPtr<ID3DBlob> serialized;
	ComPtr<ID3DBlob> errors;
	HRESULT res = D3D12SerializeRootSignature(&signatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, &errors);
	check(res, "D3D12SerializeRootSignature", errors.Get());
	check(
		device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(), IID_PPV_ARGS(&rootSignature_)),
		"CreateRootSignature"
	);

	D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineStateDesc{};
	pipelineStateDesc.pRootSignature = rootSignature_.Get();
	pipelineStateDesc.VS = { vertexShader->GetBufferPointer(), vertexShader->GetBufferSize() };
	pipelineStateDesc.PS = { pixelShader->GetBufferPointer(), pixelShader->GetBufferSize() };
	pipelineStateDesc.InputLayout = { nullptr, 0 };

	pipelineStateDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	pipelineStateDesc.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
	pipelineStateDesc.RasterizerState.DepthClipEnable = TRUE;

	pipelineStateDesc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

	pipelineStateDesc.DepthStencilState.DepthEnable = FALSE;

	pipelineStateDesc.SampleDesc.Count = 1;
	pipelineStateDesc.SampleMask = UINT_MAX;

	pipelineStateDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	pipelineStateDesc.NumRenderTargets = 1;
	pipelineStateDesc.RTVFormats[0] = format;

	check(
		device->CreateGraphicsPipelineState(&pipelineStateDesc, IID_PPV_ARGS(&pipelineState_)),
		"CreateGraphicsPipelineState"
	);
}

void TrianglePass::recordCmd(ID3D12GraphicsCommandList* cmdList, float elapsed) {
	cmdList->SetPipelineState(pipelineState_.Get());
	cmdList->SetGraphicsRootSignature(rootSignature_.Get());

	UINT data = 0;
	std::memcpy(&data, &elapsed, sizeof(float));
	cmdList->SetGraphicsRoot32BitConstant(0, data, 0);

	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	cmdList->DrawInstanced(3, 1, 0, 0);
}
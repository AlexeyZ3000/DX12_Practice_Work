#include "triangle_pass.hpp"

#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace {
	struct Vertex {
		XMFLOAT3 position;
		XMFLOAT3 normal;
	};

	const char shaderSource[] = R"(
cbuffer FrameBuffer : register(b0)
{
    float4x4 world;
    float4x4 viewProj;
    float4 lightPos;
    float4 cameraPos;
    float4 objectColor;
    float4 lightColor;
};

struct VertexInput
{
    float3 position : POSITION;
    float3 normal   : NORMAL;
};

struct VertexOutput
{
    float4 position : SV_Position;
    float3 worldPos : TEXCOORD0;
    float3 normal   : NORMAL;
};

VertexOutput vs_main(VertexInput input)
{
    VertexOutput output;

    float4 worldPos = mul(float4(input.position, 1.0), world);
    output.position = mul(worldPos, viewProj);
    output.worldPos = worldPos.xyz;
    output.normal = normalize(mul(input.normal, (float3x3)world));

    return output;
}

float4 ps_main(VertexOutput input) : SV_Target
{
    float3 N = normalize(input.normal);
    float3 L = normalize(lightPos.xyz - input.worldPos);
    float3 V = normalize(cameraPos.xyz - input.worldPos);
    float3 R = reflect(-L, N);

    float3 ambient = 0.15 * lightColor.rgb;

    float diff = max(dot(N, L), 0.0);
    float3 diffuse = diff * lightColor.rgb;

    float spec = (diff > 0.0) ? pow(max(dot(R, V), 0.0), max(lightColor.a, 1.0)) : 0.0;
    float3 specular = 0.5 * spec * lightColor.rgb;

    float3 color = (ambient + diffuse) * objectColor.rgb + specular;
    return float4(color, 1.0);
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

	ComPtr<ID3D12Resource> createUploadBuffer(ID3D12Device* device, size_t size, const void* initialData) {
		D3D12_HEAP_PROPERTIES heapProps{};
		heapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

		D3D12_RESOURCE_DESC desc{};
		desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
		desc.Width = size;
		desc.Height = 1;
		desc.DepthOrArraySize = 1;
		desc.MipLevels = 1;
		desc.Format = DXGI_FORMAT_UNKNOWN;
		desc.SampleDesc.Count = 1;
		desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

		ComPtr<ID3D12Resource> buffer;
		check(
			device->CreateCommittedResource(
				&heapProps,
				D3D12_HEAP_FLAG_NONE,
				&desc,
				D3D12_RESOURCE_STATE_GENERIC_READ,
				nullptr,
				IID_PPV_ARGS(&buffer)
			),
			"CreateCommittedResource"
		);

		void* mapped = nullptr;
		D3D12_RANGE readRange{ 0, 0 };
		check(buffer->Map(0, &readRange, &mapped), "UploadBuffer Map");
		std::memcpy(mapped, initialData, size);
		buffer->Unmap(0, nullptr);

		return buffer;
	}

} // namespace

void TrianglePass::init(ID3D12Device* device, DXGI_FORMAT format) {
	ComPtr<ID3DBlob> vertexShader = compileShader("vs_main", "vs_5_0");
	ComPtr<ID3DBlob> pixelShader = compileShader("ps_main", "ps_5_0");

	D3D12_ROOT_PARAMETER parameter{};
	parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	parameter.Descriptor.ShaderRegister = 0;
	parameter.Descriptor.RegisterSpace = 0;
	parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	D3D12_ROOT_SIGNATURE_DESC signatureDesc{};
	signatureDesc.NumParameters = 1;
	signatureDesc.pParameters = &parameter;
	signatureDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

	ComPtr<ID3DBlob> serialized;
	ComPtr<ID3DBlob> errors;
	HRESULT res = D3D12SerializeRootSignature(&signatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, &errors);
	check(res, "D3D12SerializeRootSignature", errors.Get());
	check(
		device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(), IID_PPV_ARGS(&rootSignature_)),
		"CreateRootSignature"
	);

	D3D12_INPUT_ELEMENT_DESC inputLayout[] = {
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
	};

	D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineStateDesc{};
	pipelineStateDesc.pRootSignature = rootSignature_.Get();
	pipelineStateDesc.VS = { vertexShader->GetBufferPointer(), vertexShader->GetBufferSize() };
	pipelineStateDesc.PS = { pixelShader->GetBufferPointer(), pixelShader->GetBufferSize() };
	pipelineStateDesc.InputLayout = { inputLayout, static_cast<UINT>(sizeof(inputLayout) / sizeof(inputLayout[0])) };

	pipelineStateDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	pipelineStateDesc.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
	pipelineStateDesc.RasterizerState.FrontCounterClockwise = FALSE;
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

	const Vertex vertices[] = {
		// Front (-Z)
		{ { -0.5f, -0.5f, -0.5f },{ 0.0f,  0.0f, -1.0f } },
		{ { -0.5f,  0.5f, -0.5f },{ 0.0f,  0.0f, -1.0f } },
		{ { 0.5f,  0.5f, -0.5f },{ 0.0f,  0.0f, -1.0f } },
		{ { 0.5f, -0.5f, -0.5f },{ 0.0f,  0.0f, -1.0f } },
		// Back (+Z)
		{ { 0.5f, -0.5f,  0.5f },{ 0.0f,  0.0f,  1.0f } },
		{ { 0.5f,  0.5f,  0.5f },{ 0.0f,  0.0f,  1.0f } },
		{ { -0.5f,  0.5f,  0.5f },{ 0.0f,  0.0f,  1.0f } },
		{ { -0.5f, -0.5f,  0.5f },{ 0.0f,  0.0f,  1.0f } },
		// Left (-X)
		{ { -0.5f, -0.5f,  0.5f },{ -1.0f,  0.0f,  0.0f } },
		{ { -0.5f,  0.5f,  0.5f },{ -1.0f,  0.0f,  0.0f } },
		{ { -0.5f,  0.5f, -0.5f },{ -1.0f,  0.0f,  0.0f } },
		{ { -0.5f, -0.5f, -0.5f },{ -1.0f,  0.0f,  0.0f } },
		// Right (+X)
		{ { 0.5f, -0.5f, -0.5f },{ 1.0f,  0.0f,  0.0f } },
		{ { 0.5f,  0.5f, -0.5f },{ 1.0f,  0.0f,  0.0f } },
		{ { 0.5f,  0.5f,  0.5f },{ 1.0f,  0.0f,  0.0f } },
		{ { 0.5f, -0.5f,  0.5f },{ 1.0f,  0.0f,  0.0f } },
		// Top (+Y)
		{ { -0.5f,  0.5f, -0.5f },{ 0.0f,  1.0f,  0.0f } },
		{ { -0.5f,  0.5f,  0.5f },{ 0.0f,  1.0f,  0.0f } },
		{ { 0.5f,  0.5f,  0.5f },{ 0.0f,  1.0f,  0.0f } },
		{ { 0.5f,  0.5f, -0.5f },{ 0.0f,  1.0f,  0.0f } },
		// Bottom (-Y)
		{ { -0.5f, -0.5f,  0.5f },{ 0.0f, -1.0f,  0.0f } },
		{ { -0.5f, -0.5f, -0.5f },{ 0.0f, -1.0f,  0.0f } },
		{ { 0.5f, -0.5f, -0.5f },{ 0.0f, -1.0f,  0.0f } },
		{ { 0.5f, -0.5f,  0.5f },{ 0.0f, -1.0f,  0.0f } }
	};

	const std::uint16_t indices[] = {
		 0,  1,  2,   0,  2,  3, // Front
		 4,  5,  6,   4,  6,  7, // Back
		 8,  9, 10,   8, 10, 11, // Left
		12, 13, 14,  12, 14, 15, // Right
		16, 17, 18,  16, 18, 19, // Top
		20, 21, 22,  20, 22, 23  // Bottom
	};
	indexCount_ = static_cast<std::uint32_t>(sizeof(indices) / sizeof(indices[0]));

	vertexBuffer_ = createUploadBuffer(device, sizeof(vertices), vertices);
	vbView_.BufferLocation = vertexBuffer_->GetGPUVirtualAddress();
	vbView_.SizeInBytes = static_cast<UINT>(sizeof(vertices));
	vbView_.StrideInBytes = static_cast<UINT>(sizeof(Vertex));

	indexBuffer_ = createUploadBuffer(device, sizeof(indices), indices);
	ibView_.BufferLocation = indexBuffer_->GetGPUVirtualAddress();
	ibView_.SizeInBytes = static_cast<UINT>(sizeof(indices));
	ibView_.Format = DXGI_FORMAT_R16_UINT;

	constantBuffer_.init(device);
}

void TrianglePass::recordCmd(ID3D12GraphicsCommandList* cmdList, float elapsed) {
	XMMATRIX world = XMMatrixRotationY(elapsed) * XMMatrixRotationX(elapsed * 0.6f);

	XMVECTOR eye = XMVectorSet(0.0f, 1.5f, -3.5f, 1.0f);
	XMVECTOR target = XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
	XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

	XMMATRIX view = XMMatrixLookAtLH(eye, target, up);
	XMMATRIX proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(60.0f), 1280.0f / 720.0f, 0.1f, 100.0f);

	FrameConstants cb{};
	XMStoreFloat4x4(&cb.world, XMMatrixTranspose(world));
	XMStoreFloat4x4(&cb.viewProj, XMMatrixTranspose(view * proj));
	cb.lightPos = { 2.5f, 3.0f, -2.5f, 1.0f };
	cb.cameraPos = { 0.0f, 1.5f, -3.5f, 1.0f };
	cb.objectColor = { 0.85f, 0.35f, 0.25f, 1.0f };
	cb.lightColor = { 1.0f, 1.0f, 1.0f, 32.0f };

	constantBuffer_.update(cb);

	cmdList->SetPipelineState(pipelineState_.Get());
	cmdList->SetGraphicsRootSignature(rootSignature_.Get());
	cmdList->SetGraphicsRootConstantBufferView(0, constantBuffer_.getGPUAddress());

	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	cmdList->IASetVertexBuffers(0, 1, &vbView_);
	cmdList->IASetIndexBuffer(&ibView_);
	cmdList->DrawIndexedInstanced(indexCount_, 1, 0, 0, 0);
}

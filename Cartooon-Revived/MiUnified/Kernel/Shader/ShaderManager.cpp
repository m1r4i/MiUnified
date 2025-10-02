#include "../../Logger/DebugLog.h"

#include "ShaderManager.h"

#include <fstream>
#include <nlohmann/json.hpp>

#include "../../Utilities/CharConvert.h"


namespace Shader {
	// The static getInstance() method using a static local variable for thread-safe lazy initialization (C++11 onward)
	ShaderManager& ShaderManager::getInstance() {
		static ShaderManager instance;
		return instance;
	}

	void ShaderManager::Initialize(DX11Device::DDevice* dev) {
		device_ = dev;
		layoutTypeMap_["BASIC_3D"] = Shader::VertexShaderLayouts::BASIC_3D;
		layoutTypeMap_["SPRITE"] = Shader::VertexShaderLayouts::SPRITE;
		// Add other layout types here as needed

		D3D11_SAMPLER_DESC sd = {};
		sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
		sd.MaxLOD = D3D11_FLOAT32_MAX;
		device_->GetDevice()->CreateSamplerState(&sd, &defaultSampler_);
	}

	bool ShaderManager::RegisterVertexShader(const std::string& name,
		VertexShaderLayouts layoutType,
		const std::wstring& filePath,
		const std::string& entryPoint,
		const std::string& target)
	{
		auto blob = ShaderCompiler::CompileShader(filePath, entryPoint, target);
		if (!blob) {
			DBG_ERROR("Failed to compile vertex shader: " + ToString(filePath.c_str()));
			return false;
		}

		ComPtr<ID3D11VertexShader> vs;
		HRESULT hr = device_->GetDevice()->CreateVertexShader(
			blob->GetBufferPointer(),
			blob->GetBufferSize(),
			nullptr,
			&vs
		);
		if (FAILED(hr)) {
			DBG_ERROR("Failed to create vertex shader: " + ToString(filePath.c_str()));
			return false;
		}

		const auto& descs = LayoutPresets::ALL[static_cast<size_t>(layoutType)];
		ComPtr<ID3D11InputLayout> il;
		hr = device_->GetDevice()->CreateInputLayout(
			descs.data,
			descs.count,
			blob->GetBufferPointer(),
			blob->GetBufferSize(),
			&il
		);
		if (FAILED(hr)) {
			DBG_ERROR("Failed to create input layout for vertex shader: " + ToString(filePath.c_str()));
			return false;
		}


		vertexShaders_[name] = { name, vs, il, blob };
		return true;
	}


	void ShaderManager::SetVertexShader(const std::string& name) {
		auto it = vertexShaders_.find(name);
		if (it == vertexShaders_.end()) {
			DBG_WARN("Vertex shader not found: " + name);
			return;
		}

		const auto& pkg = it->second;
		device_->GetContext()->IASetInputLayout(pkg.layout.Get());
		device_->GetContext()->VSSetShader(pkg.shader.Get(), nullptr, 0);
	}


	bool ShaderManager::RegisterPixelShader(const std::string& name,
		const std::wstring& filePath,
		const std::string& entryPoint,
		const std::string& target)
	{
		auto blob = ShaderCompiler::CompileShader(filePath, entryPoint, target);
		if (!blob) {
			DBG_ERROR("Failed to compile pixel shader: " + ToString(filePath.c_str()));
			return false;
		}

		ComPtr<ID3D11PixelShader> ps;
		HRESULT hr = device_->GetDevice()->CreatePixelShader(
			blob->GetBufferPointer(),
			blob->GetBufferSize(),
			nullptr,
			&ps
		);
		if (FAILED(hr)) {
			DBG_ERROR("Failed to create pixel shader: " + ToString(filePath.c_str()));
		}

		pixelShaders_[name] = ps;
		return true;
	}

	void ShaderManager::SetPixelShader(const std::string& name) {
		auto it = pixelShaders_.find(name);
		if (it == pixelShaders_.end()) { 
			DBG_WARN("Pixel shader not found: " + name);
			return;
		}
		device_->GetContext()->PSSetShader(it->second.Get(), nullptr, 0);
	}

	HRESULT ShaderManager::CreateVertexConstantBuffer(UINT _size) {
		if (vertexConstantBuffer_) {
			DBG_ERROR("Vertex constant buffer already created.");
			throw std::runtime_error("Vertex constant buffer already created.");
		}

		D3D11_BUFFER_DESC bufferDesc = {};
		bufferDesc.ByteWidth = (_size + 15) & ~15U;
		bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
		bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

		HRESULT hr = device_->GetDevice()->CreateBuffer(&bufferDesc, nullptr, &vertexConstantBuffer_);
		if (FAILED(hr)) {
			DBG_ERROR("Failed to create vertex constant buffer.");
			throw std::runtime_error("Failed to create vertex constant buffer.");
		}
		return hr;
	}

	HRESULT ShaderManager::CreatePixelConstantBuffer(UINT _size) {
		if (pixelConstantBuffer_) {
			DBG_ERROR("Pixel constant buffer already created.");
			throw std::runtime_error("Pixel constant buffer already created.");
		}

		D3D11_BUFFER_DESC bufferDesc = {};
		bufferDesc.ByteWidth = (_size + 15) & ~15U;
		bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
		bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

		HRESULT hr = device_->GetDevice()->CreateBuffer(&bufferDesc, nullptr, &pixelConstantBuffer_);
		if (FAILED(hr)) {
			DBG_ERROR("Failed to create pixel constant buffer.");
			throw std::runtime_error("Failed to create pixel constant buffer.");
		}
		return hr;
	}

	void ShaderManager::UpdateVertexConstantBuffer(const void* _data, size_t _size) {
		if (!vertexConstantBuffer_) {
			DBG_ERROR("Vertex constant buffer not created.");
			throw std::runtime_error("Vertex constant buffer not created.");
		}

		D3D11_MAPPED_SUBRESOURCE mappedResource;
		HRESULT hr = device_->GetContext()->Map(vertexConstantBuffer_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
		if (FAILED(hr)) {
			DBG_ERROR("Failed to map vertex constant buffer.");
			throw std::runtime_error("Failed to map vertex constant buffer.");
		}

		memcpy(mappedResource.pData, _data, _size);
		device_->GetContext()->Unmap(vertexConstantBuffer_.Get(), 0);
	}

	void ShaderManager::UpdatePixelConstantBuffer(const void* _data, size_t _size) {
		if (!pixelConstantBuffer_) {
			DBG_ERROR("Pixel constant buffer not created.");
			throw std::runtime_error("Pixel constant buffer not created.");
		}

		D3D11_MAPPED_SUBRESOURCE mappedResource;
		HRESULT hr = device_->GetContext()->Map(pixelConstantBuffer_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
		if (FAILED(hr)) {
			DBG_ERROR("Failed to map pixel constant buffer.");
			throw std::runtime_error("Failed to map pixel constant buffer.");
		}

		memcpy(mappedResource.pData, _data, _size);
		device_->GetContext()->Unmap(pixelConstantBuffer_.Get(), 0);
	}

	void ShaderManager::BindVertexConstantBuffer(UINT _slot) {
		if (!vertexConstantBuffer_) {
			DBG_ERROR("Vertex constant buffer not created.");
			throw std::runtime_error("Vertex constant buffer not created.");
		}
		device_->GetContext()->VSSetConstantBuffers(_slot, 1, vertexConstantBuffer_.GetAddressOf());
	}

	void ShaderManager::BindPixelConstantBuffer(UINT _slot) {
		if (!pixelConstantBuffer_) {
			DBG_ERROR("Pixel constant buffer not created.");
			throw std::runtime_error("Pixel constant buffer not created.");
		}
		device_->GetContext()->PSSetConstantBuffers(_slot, 1, pixelConstantBuffer_.GetAddressOf());
	}

	bool ShaderManager::RegisterShadersFromConfigFile(const std::string& configFilePath) {
		// JSONファイルをパース
		std::ifstream file(configFilePath);
		if (!file.is_open()) {
			DBG_ERROR("Failed to open shader config file: " + configFilePath);
			return false;
		}

		nlohmann::json jsonConfig;
		try {
			file >> jsonConfig;
		}
		catch (const nlohmann::json::parse_error& e) {
			DBG_ERROR("Failed to parse shader config file: " + std::string(e.what()));
			return false;
		}
		DBG_INFO("Shader config file parsed successfully: " + configFilePath);

		// シェーダー情報を登録
		try {
			for (const auto& shaderEntry : jsonConfig["shaders"]) {
				// シェーダー名
				std::string name = shaderEntry["name"];

				// 頂点シェーダーの登録
				const auto& vsData = shaderEntry["vertexShader"];
				std::string vsPathStr = vsData["path"];
				std::string vsEntryPoint = vsData["entryPoint"];
				std::string vsTarget = vsData["target"];
				std::string layoutStr = shaderEntry["inputLayout"];

				std::wstring vsPathWStr = ToWString(vsPathStr.c_str());

				DBG_INFO("Registering shader: " + name + ", Vertex Shader Path: " + vsPathStr + ", Entry Point: " + vsEntryPoint + ", Target: " + vsTarget + ", Input Layout: " + layoutStr);

				// 入力レイアウトの選択
				Shader::VertexShaderLayouts layoutType;
				if (layoutTypeMap_.count(layoutStr)) { // 新しいmapを使用
					layoutType = layoutTypeMap_.at(layoutStr);
				}
				else {
					DBG_ERROR("Unknown input layout '" + layoutStr + "' for shader '" + name + "'");
					continue;
				}

				if (!RegisterVertexShader(name, layoutType, vsPathWStr, vsEntryPoint, vsTarget)) {
					DBG_ERROR("Failed to register vertex shader '" + name + "' at path: " + vsPathStr);
					continue;
				}

				// ピクセルシェーダーの登録
				const auto& psData = shaderEntry["pixelShader"];
				std::string psPathStr = psData["path"];
				std::string psEntryPoint = psData["entryPoint"];
				std::string psTarget = psData["target"];
				std::wstring psPathWStr = ToWString(psPathStr.c_str());

				if (!RegisterPixelShader(name, psPathWStr, psEntryPoint, psTarget)) {
					DBG_ERROR("Failed to register pixel shader '" + name + "' at path: " + psPathStr);
					continue;
				}

				DBG_INFO("Registered shader set: " + name);
			}
		}
		catch (const std::exception& e) {
			DBG_ERROR("Error while registering shaders from config: " + std::string(e.what()));
			return false;
		}

		DBG_INFO("All shaders registered from config successfully.");
		return true;
	}
	void ShaderManager::BindDefaultSamplerPS(UINT slot) {
		ID3D11SamplerState* s = defaultSampler_.Get();
		device_->GetContext()->PSSetSamplers(slot, 1, &s);
	}
}


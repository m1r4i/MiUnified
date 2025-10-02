#pragma once
#include "../../Logger/DebugLog.h"

#include <d3dcompiler.h>
#include <string>
#include <stdexcept>
#include <memory>
#include <iostream>
#include "../../Utilities/ComPtr.h"

#pragma comment(lib, "d3dcompiler.lib")

namespace Shader {
	class ShaderCompiler {
	public:
		/// <summary>
		/// シェーダーのコンパイル
		/// </summary>
		static ComPtr<ID3DBlob> CompileShader(const std::wstring& filePath, const std::string& entryPoint, const std::string& target) {
			ComPtr<ID3DBlob> shaderBlob;
			ComPtr<ID3DBlob> errorBlob;

			HRESULT hr = D3DCompileFromFile(
				filePath.c_str(),
				nullptr,
				D3D_COMPILE_STANDARD_FILE_INCLUDE,
				entryPoint.c_str(),
				target.c_str(),
				D3DCOMPILE_ENABLE_STRICTNESS,
				0,
				shaderBlob.GetAddressOf(),
				errorBlob.GetAddressOf()
			);

			if (FAILED(hr)) {
				if (errorBlob) {
					std::cerr << "Shader compilation error: " << static_cast<const char*>(errorBlob->GetBufferPointer()) << std::endl;
					DBG_ERROR("Shader compilation error: " + std::string(static_cast<const char*>(errorBlob->GetBufferPointer())));
				}
				throw std::runtime_error("Failed to compile shader: " + std::string(filePath.begin(), filePath.end()));
			}

			DBG_INFO("Shader compiled successfully: " + std::string(filePath.begin(), filePath.end()));
			return shaderBlob;
		}
	};
};
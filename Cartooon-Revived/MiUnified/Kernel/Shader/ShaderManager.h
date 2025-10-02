#pragma once
#include <d3d11.h>
#include <string>
#include <unordered_map>
#include <array>

#include "ShaderCompiler.h"
#include "ShaderStructs.h"
#include "ShaderLayoutPresets.h"
#include "../Graphics/DDevice.h"

#include "../../Utilities/ComPtr.h"


namespace Shader {

    struct VertexShaderPackage {
        std::string name;
        ComPtr<ID3D11VertexShader> shader;
        ComPtr<ID3D11InputLayout> layout;
        ComPtr<ID3DBlob> blob;
    };

    class ShaderManager {
    public:
        // Delete the copy constructor and assignment operator to prevent cloning
        ShaderManager(const ShaderManager&) = delete;
        ShaderManager& operator=(const ShaderManager&) = delete;

        // Static method to get the single instance of the class
        static ShaderManager& getInstance();

        /// <summary>
        /// Initializes the shader manager with the D3D11 device.
        /// This method must be called once before using any other methods.
        /// </summary>
        void Initialize(DX11Device::DDevice* dev);

        /// <summary>
        /// Registers a vertex shader and its input layout with a given name.
        /// </summary>
        bool RegisterVertexShader(const std::string& name,
            VertexShaderLayouts layoutType,
            const std::wstring& filePath,
            const std::string& entryPoint,
            const std::string& target);


        /// <summary>
        /// Sets a previously registered vertex shader and input layout.
        /// </summary>
        void SetVertexShader(const std::string& name);


        /// <summary>
        /// Registers a pixel shader with a given name.
        /// </summary>
        bool RegisterPixelShader(const std::string& name,
            const std::wstring& filePath,
            const std::string& entryPoint,
            const std::string& target);

        /// <summary>
        /// Sets a previously registered pixel shader.
        /// </summary>
        void SetPixelShader(const std::string& name);

        /// <summary>
        /// Registers multiple shaders from a configuration file.
        /// </summary>
        bool RegisterShadersFromConfigFile(const std::string& configFilePath);

        /// <summary>
        /// Creates a vertex constant buffer. Throws a runtime_error if already created.
        /// </summary>
        HRESULT CreateVertexConstantBuffer(UINT size);

        /// <summary>
        /// Creates a pixel constant buffer. Throws a runtime_error if already created.
        /// </summary>
        HRESULT CreatePixelConstantBuffer(UINT size);

        /// <summary>
        /// Updates the data in the vertex constant buffer. Throws a runtime_error if not created.
        /// </summary>
        void UpdateVertexConstantBuffer(const void* data, size_t size);

        /// <summary>
        /// Updates the data in the pixel constant buffer. Throws a runtime_error if not created.
        /// </summary>
        void UpdatePixelConstantBuffer(const void* data, size_t size);

        /// <summary>
        /// Binds the vertex constant buffer to a specific slot. Throws a runtime_error if not created.
        /// </summary>
        void BindVertexConstantBuffer(UINT slot = 0);

        /// <summary>
        /// Binds the pixel constant buffer to a specific slot. Throws a runtime_error if not created.
        /// </summary>
        void BindPixelConstantBuffer(UINT slot = 0);

        void BindDefaultSamplerPS(UINT slot = 0);

    private:
        // Private constructor to prevent direct instantiation
        ShaderManager() = default;

        DX11Device::DDevice* device_ = nullptr;

        std::unordered_map<std::string, VertexShaderPackage> vertexShaders_;
        std::unordered_map<std::string, ComPtr<ID3D11PixelShader>> pixelShaders_;
        std::unordered_map<std::string, Shader::VertexShaderLayouts> layoutTypeMap_;

        ComPtr<ID3D11Buffer> vertexConstantBuffer_;
        ComPtr<ID3D11Buffer> pixelConstantBuffer_;

        ComPtr<ID3D11SamplerState> defaultSampler_;
    };
}

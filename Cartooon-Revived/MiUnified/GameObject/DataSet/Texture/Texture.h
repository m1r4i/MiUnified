#pragma once
#include <string>
#include <memory>
#include <wrl/client.h>
#include <d3d11.h>

namespace GameObjectSystem::DataSet {
    class Texture {
    public:
        Texture(Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv,
            int width,
            int height,
            std::string path)
            : m_srv(std::move(srv)),
            m_width(width),
            m_height(height),
            m_path(std::move(path)) {
        }

        ID3D11ShaderResourceView* GetSRV() const { return m_srv.Get(); }
        int GetWidth() const { return m_width; }
        int GetHeight() const { return m_height; }
        const std::string& GetPath() const { return m_path; }

    private:
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
        int m_width = 0;
        int m_height = 0;
        std::string m_path;
    };
}

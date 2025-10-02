#include "../../Logger/DebugLog.h"
#include "TextureManager.h"

#include <DirectXTex.h>
#include <filesystem>
#include <comdef.h>

namespace GameObjectSystem {
    namespace Resource {
        std::shared_ptr<DataSet::Texture> TextureManager::Load(const std::string& path) {
            // キャッシュチェック
            if (auto cached = m_cache[path].lock()) {
                return cached;
            }

            // まずフルパスを作っておく
            std::filesystem::path p(path);
            std::filesystem::path absPath = std::filesystem::absolute(p);

            DBG_INFO("Trying to load texture: " + absPath.string());

            if (!std::filesystem::exists(absPath)) {
                DBG_ERROR("Texture file not found: " + absPath.string());
                return nullptr;
            }

            DirectX::TexMetadata meta;
            DirectX::ScratchImage img;

            HRESULT hr;
            auto ext = absPath.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

            if (ext == ".tga") {
                hr = DirectX::LoadFromTGAFile(absPath.c_str(), &meta, img);
            }
            else if (ext == ".dds") {
                hr = DirectX::LoadFromDDSFile(absPath.c_str(), DirectX::DDS_FLAGS_NONE, &meta, img);
            }
            else {
                hr = DirectX::LoadFromWICFile(absPath.c_str(), DirectX::WIC_FLAGS_NONE, &meta, img);
            }
            if (FAILED(hr)) {
                _com_error err(hr);
                DBG_ERROR("[TextureManager] WIC Load failed: " +
                    absPath.string() +
                    " hr=0x" + std::format("{:08X}", static_cast<unsigned long>(hr)) +
                    " msg=" + ToString(err.ErrorMessage()));
                return nullptr;
            }

            Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
            hr = DirectX::CreateShaderResourceView(
                m_device,
                img.GetImages(),
                img.GetImageCount(),
                meta,
                &srv
            );
            if (FAILED(hr)) {
                DBG_ERROR("Failed to create SRV for texture: " + absPath.string());
                return nullptr;
            }

            auto tex = std::make_shared<DataSet::Texture>(
                srv,
                static_cast<int>(meta.width),
                static_cast<int>(meta.height),
                absPath.string()
            );

            m_cache[path] = tex;

            DBG_INFO("Loaded texture: " + absPath.string());
            return tex;
        }


    } // namespace Resource
} // namespace GameObjectSystem

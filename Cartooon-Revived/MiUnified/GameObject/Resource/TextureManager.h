#pragma once
#include <unordered_map>
#include <memory>
#include <string>
#include <wrl/client.h>
#include <d3d11.h>
#include "../DataSet/Texture/Texture.h"

using namespace GameObjectSystem::DataSet;

namespace GameObjectSystem {
    namespace DataSet {
        class Texture;
    }
    namespace Resource {
        class TextureManager {
        public:
            TextureManager(ID3D11Device* device, ID3D11DeviceContext* context)
                : m_device(device), m_context(context) {
            }

            std::shared_ptr<DataSet::Texture> Load(const std::string& path);

        private:
            ID3D11Device* m_device;
            ID3D11DeviceContext* m_context;
            std::unordered_map<std::string, std::weak_ptr<Texture>> m_cache;
        };
    }
}
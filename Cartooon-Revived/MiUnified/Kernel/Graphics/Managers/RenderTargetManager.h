#pragma once
#include "../../../Logger/DebugLog.h"
#include <d3d11.h>
#include <string>
#include <memory>
#include <unordered_map>
#include <stdexcept>  // for std::runtime_error
#include <iostream>   // for std::cerr (ログ用)

#include "../GraphicResources/RenderTarget.h"
#include "RenderTargetManager.h"
#include "../Renderer/RenderContext.h"

#include "../../../Utilities/ComPtr.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace DX11Device {
    namespace Manager {

        class RenderTargetManager
        {
        public:
            RenderTargetManager();
            ~RenderTargetManager();

            // 登録（同名存在時は上書き or エラーにする）
            std::shared_ptr<DX11Device::GraphicResources::RenderTarget>
                RegisterRenderTarget(const std::string& name, std::shared_ptr<DX11Device::GraphicResources::RenderTarget> renderTarget);

            // 安全な取得（存在しない場合は例外 or nullptr）
            std::shared_ptr<DX11Device::GraphicResources::RenderTarget>
                GetRenderTarget(const std::string& name) const
            {
                auto it = targets_.find(name);
                if (it == targets_.end()) {
					DBG_ERROR("RenderTarget not found: " + name);
                    throw std::runtime_error("[Error] RenderTarget not found.");
                    return nullptr;
                }
                return it->second;
            }

            // 解放（存在しない場合は警告）
            void ReleaseRenderTarget(const std::string& name);

            // 全解放
            void ReleaseAll();
        private:
            std::unordered_map<std::string, std::shared_ptr<DX11Device::GraphicResources::RenderTarget>> targets_;
			GameObjectSystem::RenderContext rc_;
        };

    }
}

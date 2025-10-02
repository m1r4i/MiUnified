#include "../../../Logger/DebugLog.h"
#include "RenderTargetManager.h"


namespace DX11Device {
	namespace Manager {

		RenderTargetManager::RenderTargetManager() {}

		RenderTargetManager::~RenderTargetManager() {
			ReleaseAll();
		}

		std::shared_ptr<GraphicResources::RenderTarget> RenderTargetManager::RegisterRenderTarget(
			const std::string& name,
			std::shared_ptr<GraphicResources::RenderTarget> renderTarget) {
			if (!renderTarget) {
				DBG_ERROR("RenderTargetManager::RegisterRenderTarget: renderTarget is null");
				throw std::invalid_argument("RenderTargetManager::RegisterRenderTarget: renderTarget is null");
			}

			auto it = targets_.find(name);
			if (it != targets_.end()) {
				DBG_WARN("RenderTarget "+name+" is already registered Overwriting");
				it->second = renderTarget;
			}
			else {
				targets_.emplace(name, renderTarget);
			}
			return renderTarget;
		}


		void RenderTargetManager::ReleaseRenderTarget(const std::string& name) {
			auto it = targets_.find(name);
			if (it == targets_.end()) {
				DBG_WARN("Cannot release RenderTarget " + name + " not found");

				return;
			}
			targets_.erase(it);
		}

		void RenderTargetManager::ReleaseAll() {
			targets_.clear();
		}

	}
}
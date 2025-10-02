#pragma once
#include "SceneManager.h" 
#include "../../MiUnified/Kernel/Graphics/Renderer/RenderQueue.h"
#include "../../MiUnified/Kernel/Graphics/Renderer/RenderContext.h"
#include "../../MiUnified/Kernel/Graphics/GraphicResources/RenderTargetContext.h"
#include "../../MiUnified/Kernel/Graphics/Ultralight/UltralightSystem.h"
#include "../../MiUnified/Kernel/Shader/ShaderManager.h"
#include "../../MiUnified/GameObject/Components/Renderer/ModelRenderer.h"
#include "../../MiUnified/GameObject/Components/Renderer/SpriteRenderer.h"
#include "../../MiUnified/GameObject/Components/Renderer/WidgetRenderer.h"
#include "../../MiUnified/GameObject/GameObject.h"
#include "../../ProjectDefine.h"

namespace Scene {

    class IScene {
    public:
        explicit IScene(GameObjectSystem::RenderContext rc) : rc_(rc) {
            // ビューポート/レンダーターゲット初期化を共通化
            DX11Device::Profiles::ViewportProfileDesc vpDesc{};
            vpDesc.width = WINDOW_WIDTH;
            vpDesc.height = WINDOW_HEIGHT;

            rtc_ = std::make_unique<DX11Device::GraphicResources::RenderTargetContext>(
                rc_.pDDevice->GetDevice().Get(),
                vpDesc,
                WINDOW_WIDTH,
                WINDOW_HEIGHT
            );
        }

        virtual ~IScene() {
            for (auto& obj : sceneObjects_) delete obj.second;
            sceneObjects_.clear();
        }

        // シーン開始時
        virtual void OnEnter() = 0;

        // 更新
        virtual void Update(float deltaTime) = 0;

        // 描画 (共通化)
        void Render() {
            // Ultralight 更新
            auto* r = UltralightSystem::Renderer();
            if (r) {
                r->Update();
                r->Render();
            }

            // --- 3Dモデル描画 ---
            sm_.SetVertexShader("ObjectShaderTest");
            sm_.SetPixelShader("ObjectShaderTest");
            for (auto& [name, obj] : sceneObjects_) {
                if (!obj->IsActive()) continue;
                auto* renderer = obj->GetComponent<GameObjectSystem::Renderer::ModelRenderer>();
                if (renderer) renderer->Submit(rq_, rc_);
            }
            rq_.Sort();
            rq_.DrawAll(rc_);
            rq_.Clear();

            // --- スプライト描画 ---
            sm_.SetVertexShader("Sprite");
            sm_.SetPixelShader("Sprite");
            for (auto& [name, obj] : sceneObjects_) {
                if (!obj->IsActive()) continue;
                auto* renderer = obj->GetComponent<GameObjectSystem::Renderer::SpriteRenderer>();
                if (renderer) renderer->Submit(rq_, rc_);
            }
            rq_.Sort();
            rq_.DrawAll(rc_);
            rq_.Clear();

            // --- Widget描画 ---
            for (auto& [name, obj] : sceneObjects_) {
                if (!obj->IsActive()) continue;
                auto* renderer = obj->GetComponent<GameObjectSystem::Renderer::WidgetRenderer>();
                if (renderer) renderer->Submit(rq_, rc_);
            }
            rq_.Sort();
            rq_.DrawAll(rc_);
            rq_.Clear();
        }

        // シーン終了時
        virtual void OnUnload() = 0;

        // Update 内部で GameObject の Update を回す共通処理
        void SystemUpdate(float deltaTime) {
            for (auto& [name, obj] : sceneObjects_) {
                if (!obj->IsActive()) continue;
                obj->Update(deltaTime);
            }
        }

    protected:
        Shader::ShaderManager& sm_ = Shader::ShaderManager::getInstance();
		std::vector<std::shared_ptr<GameObjectSystem::DataSet::ModelData>> models_;
        std::unordered_map<std::string, GameObjectSystem::GameObject*> sceneObjects_;
        GameObjectSystem::RenderQueue rq_;
        GameObjectSystem::RenderContext rc_;
        std::unique_ptr<DX11Device::GraphicResources::RenderTargetContext> rtc_;
    };

} // namespace Scene

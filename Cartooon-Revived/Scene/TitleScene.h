#pragma once
#include "../MiUnified/Logger/DebugLog.h"
#define _WINSOCKAPI_
#include "../MiUnified/Scene/IScene.h"
#include "../MiUnified/GameObject/DataSet/Model/ModelData.h"
#include "../MiUnified/GameObject/Components/Transform/Transform.h"
#include "../MiUnified/GameObject/Components/Renderer/ModelRenderer.h"
#include "../MiUnified/GameObject/Components/Renderer/WidgetRenderer.h"

#include "../MiUnified/Event/EventHandlerMixin.h"
#include "../MiUnified/Event/EventDispatcher.h"

#include "../Extensions/HoIP/hoip_protocol.h"
#include "../Extensions/HoIP/hoip_client.h"

#include "../Extensions/HoIP/Event/hoip_event.h"

class TitleScene : public Scene::IScene, public EventHandlerMixin {
public:
    TitleScene(GameObjectSystem::RenderContext rc) : IScene(rc) {
        // --- オブジェクト作成 ---
        sceneObjects_.emplace("Board", new GameObjectSystem::GameObject("Board"));
        sceneObjects_["Board"]->AddComponent<GameObjectSystem::Transform>();
        models_.emplace_back(std::make_shared<GameObjectSystem::DataSet::ModelData>());
        models_[0]->Load("Assets/Model/Dart/board/bd.fbx", rc_, 1.0f, true, true);
        sceneObjects_["Board"]
            ->AddComponent<GameObjectSystem::Renderer::ModelRenderer>(models_[0])
            ->SetModel(models_[0]);

        sceneObjects_.emplace("Dart", new GameObjectSystem::GameObject("Dart"));
        sceneObjects_["Dart"]->AddComponent<GameObjectSystem::Transform>();
        models_.emplace_back(std::make_shared<GameObjectSystem::DataSet::ModelData>());
        models_[1]->Load("Assets/Model/Dart/dart/dart.fbx", rc_, 1.0f, true, true);
        sceneObjects_["Dart"]
            ->AddComponent<GameObjectSystem::Renderer::ModelRenderer>(models_[1])
            ->SetModel(models_[1]);

        sceneObjects_.emplace("TestSprite", new GameObjectSystem::GameObject("TestSprite"));
        auto sprite = sceneObjects_["TestSprite"]
            ->AddComponent<GameObjectSystem::Renderer::WidgetRenderer>("Assets/UI/Score_Test.html", rc_);
        sprite->SetPositionPx(150, 540);
        sprite->SetSizePx(300, 1080);
        client_ = std::make_unique<hoip::Client>();
    }

    void OnEnter() override {
        DBG_INFO("=== Title Scene Start ===");
        sm_.SetVertexShader("ObjectShaderTest");
        sm_.SetPixelShader("ObjectShaderTest");

        sm_.CreateVertexConstantBuffer(sizeof(DirectX::SimpleMath::Matrix) * 2);
        sm_.CreatePixelConstantBuffer(sizeof(GameObjectSystem::DataSet::ModelData::Material));

        client_->GetDispatcher().AddListener(this);
        client_->start();
    }

    void Update(float deltaTime) override {
        client_->poll_events();


        sceneObjects_["Board"]
            ->GetComponent<GameObjectSystem::Transform>()
            ->SetPosition({ 5.0f, 0.0f, 50.0f });
        sceneObjects_["Board"]
            ->GetComponent<GameObjectSystem::Transform>()
            ->SetScale({ 0.5f, 0.5f, 0.5f });
        sceneObjects_["Board"]
            ->GetComponent<GameObjectSystem::Transform>()
            ->SetRotationEuler({ 0.0f, 180.0f, 0.0f });


        SystemUpdate(deltaTime);
    }

    void OnHandData(HandDataEvent& e) override {
        auto* dartTr = sceneObjects_["Dart"]->GetComponent<GameObjectSystem::Transform>();
        dartTr->SetPosition({
            -(e.frame.data.handCenterPos[0]*40) + 20.0f,
            -(e.frame.data.handCenterPos[1]*40) + 20.0f,
            0.0f
            });
    }

    void OnThrowDetected(ThrowDetectedEvent& e) override {
        DBG_INFO("Throw detected seq=" + std::to_string(e.event.seq));
        DBG_INFO(std::to_string(e.event.data.direction[0]));
    }

    void OnConnectionStatus(ConnectionStatusEvent& e) override {
        DBG_INFO(e.connected ? "HoIP Connected" : "HoIP Disconnected");
    }

    void OnUnload() override {
        if (client_) {
            client_->stop();                  
            client_->GetDispatcher().RemoveListener(this);
        }
        client_.reset();
        DBG_INFO("=== Title Scene End ===");
    }

private:
	std::unique_ptr<hoip::Client> client_;
};
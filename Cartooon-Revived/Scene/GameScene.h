#pragma once
#include "../MiUnified/Logger/DebugLog.h"
#define _WINSOCKAPI_
#include "../MiUnified/Scene/IScene.h"
#include "../MiUnified/GameObject/DataSet/Model/ModelData.h"
#include "../MiUnified/GameObject/Components/Transform/Transform.h"
#include "../MiUnified/GameObject/Components/Renderer/ModelRenderer.h"
#include "../MiUnified/GameObject/Components/Renderer/WidgetRenderer.h"
#include "../MiUnified/GameObject/Components/Rigidbody/Rigidbody.h"

#include "../MiUnified/Event/EventHandlerMixin.h"
#include "../MiUnified/Event/EventDispatcher.h"

#include "../Extensions/HoIP/hoip_protocol.h"
#include "../Extensions/HoIP/hoip_client.h"

#include "../Extensions/HoIP/Event/hoip_event.h"

class GameScene : public Scene::IScene, public EventHandlerMixin {
public:
    GameScene(GameObjectSystem::RenderContext rc) : IScene(rc), isThrown_(false) {
        // --- ボード作成 ---
        sceneObjects_.emplace("Board", new GameObjectSystem::GameObject("Board"));
        sceneObjects_["Board"]->AddComponent<GameObjectSystem::Transform>();
        models_.emplace_back(std::make_shared<GameObjectSystem::DataSet::ModelData>());
        models_[0]->Load("Assets/Model/Dart/board/bd.fbx", rc_, 1.0f, true, true);
        sceneObjects_["Board"]
            ->AddComponent<GameObjectSystem::Renderer::ModelRenderer>(models_[0])
            ->SetModel(models_[0]);
        sceneObjects_["Board"]
            ->GetComponent<GameObjectSystem::Transform>()
            ->SetPosition({ 5.0f, 0.0f, 50.0f });
        sceneObjects_["Board"]
            ->GetComponent<GameObjectSystem::Transform>()
            ->SetScale({ 0.5f, 0.5f, 0.5f });
        sceneObjects_["Board"]
            ->GetComponent<GameObjectSystem::Transform>()
            ->SetRotationEuler({ 0.0f, 180.0f, 0.0f });

        // --- ダーツ作成 (Rigidbody追加) ---
        sceneObjects_.emplace("Dart", new GameObjectSystem::GameObject("Dart"));
        sceneObjects_["Dart"]->AddComponent<GameObjectSystem::Transform>();
        models_.emplace_back(std::make_shared<GameObjectSystem::DataSet::ModelData>());
        models_[1]->Load("Assets/Model/Dart/dart/dart.fbx", rc_, 1.0f, true, true);
        sceneObjects_["Dart"]
            ->AddComponent<GameObjectSystem::Renderer::ModelRenderer>(models_[1])
            ->SetModel(models_[1]);

        // Rigidbodyを追加 (質量0.025kg = 25g, ダーツの一般的な重さ)
        auto* dartRb = sceneObjects_["Dart"]->AddComponent<GameObjectSystem::Rigidbody>(0.025f);
        dartRb->SetUseGravity(false);  // 投げるまで重力無効
        dartRb->SetKinematic(true);    // 投げるまで物理演算無効

        // --- UI作成 ---
        sceneObjects_.emplace("Sidebar_Connecting", new GameObjectSystem::GameObject("Sidebar_Connecting"));
        auto sprite = sceneObjects_["Sidebar_Connecting"]
            ->AddComponent<GameObjectSystem::Renderer::WidgetRenderer>("Assets/UI/Connecting.html", rc_);
        sprite->SetPositionPx(150, 540);
        sprite->SetSizePx(300, 1080);

        sceneObjects_.emplace("Sidebar_Connected", new GameObjectSystem::GameObject("Sidebar_Connected"));
        auto sprite2 = sceneObjects_["Sidebar_Connected"]
            ->AddComponent<GameObjectSystem::Renderer::WidgetRenderer>("Assets/UI/Connected_test.html", rc_);
        sprite2->SetPositionPx(150, 540);
        sprite2->SetSizePx(300, 1080);
        sceneObjects_["Sidebar_Connected"]->SetActive(false);

        client_ = std::make_unique<hoip::Client>();
    }

    void OnEnter() override {
        DBG_INFO("=== GameScene Start ===");
        sm_.SetVertexShader("ObjectShaderTest");
        sm_.SetPixelShader("ObjectShaderTest");

        sm_.CreateVertexConstantBuffer(sizeof(DirectX::SimpleMath::Matrix) * 2);
        sm_.CreatePixelConstantBuffer(sizeof(GameObjectSystem::DataSet::ModelData::Material));

        client_->GetDispatcher().AddListener(this);
        client_->start();
    }

    void Update(float deltaTime) override {
        client_->poll_events();

        // 投擲後の物理演算更新
        if (isThrown_) {
            UpdateDartPhysics(deltaTime);
        }

        SystemUpdate(deltaTime);
    }

    void OnHandData(HandDataEvent& e) override {
        // 投げていない間は手の位置に追従
        if (!isThrown_) {
            auto* dartTr = sceneObjects_["Dart"]->GetComponent<GameObjectSystem::Transform>();
            dartTr->SetPosition({
                -(e.frame.data.handCenterPos[0] * 40) + 20.0f,
                -(e.frame.data.handCenterPos[1] * 40) + 20.0f,
                0.0f
                });
        }
    }

    void OnThrowDetected(ThrowDetectedEvent& e) override {
        DBG_INFO("Throw detected seq=" + std::to_string(e.event.seq));
        DBG_INFO("Direction: X=" + std::to_string(e.event.data.direction[0]) +
            " Y=" + std::to_string(e.event.data.direction[1]) +
            " Z=" + std::to_string(e.event.data.direction[2]));

        // 投擲処理
        ThrowDart(e.event.data.direction, e.event.data.speed[0]);
    }

    void OnConnectionStatus(ConnectionStatusEvent& e) override {
        if (e.connected) {
            sceneObjects_["Sidebar_Connected"]->SetActive(true);
            sceneObjects_["Sidebar_Connecting"]->SetActive(false);
        }
        else {
            sceneObjects_["Sidebar_Connected"]->SetActive(false);
            sceneObjects_["Sidebar_Connecting"]->SetActive(true);
        }
    }

    void OnUnload() override {
        if (client_) {
            client_->stop();
            client_->GetDispatcher().RemoveListener(this);
        }
        client_.reset();
        DBG_INFO("=== GameScene End ===");
    }

private:
    std::unique_ptr<hoip::Client> client_;
    bool isThrown_;

    // ダーツを投げる
    void ThrowDart(const float direction[3], float speed) {
        auto* dartRb = sceneObjects_["Dart"]->GetComponent<GameObjectSystem::Rigidbody>();
        auto* dartTr = sceneObjects_["Dart"]->GetComponent<GameObjectSystem::Transform>();

        if (!dartRb || !dartTr) return;

        // 物理演算を有効化
        dartRb->SetKinematic(false);
        dartRb->SetUseGravity(true);
        dartRb->SetDrag(0.1f);  // 空気抵抗

        // 投擲方向と速度を設定
        // 方向ベクトルを正規化して速度をかける
        DirectX::XMVECTOR dir = DirectX::XMVectorSet(
            direction[0],         // Xそのまま
            -direction[1],        // 下が+ → 上が+に反転
            -direction[2],        // 手前+ → 奥+に反転
            0.0f
        );
        dir = DirectX::XMVector3Normalize(dir);

        dir = DirectX::XMVector3Normalize(dir);
        DirectX::XMVECTOR forward = DirectX::XMVectorSet(0, 0, 1, 0); // ワールド前方向
        dir = DirectX::XMVectorLerp(dir, forward, 0.5f); // 50%前方向を混ぜる
        dir = DirectX::XMVector3Normalize(dir);

        // 速度スケール (必要に応じて調整)
        float velocityScale = speed * 1000.0f;  // speedの単位に応じて調整
        DirectX::XMVECTOR velocity = DirectX::XMVectorScale(dir, velocityScale);

        DirectX::XMFLOAT3 vel;
        DirectX::XMStoreFloat3(&vel, velocity);
        dartRb->SetVelocity(vel);

        // ダーツの向きを投擲方向に合わせる
        UpdateDartRotation(dartTr, vel);

        isThrown_ = true;
        DBG_INFO("Dart thrown with velocity: " +
            std::to_string(vel.x) + ", " +
            std::to_string(vel.y) + ", " +
            std::to_string(vel.z));
    }

    // ダーツの物理演算更新
    void UpdateDartPhysics(float deltaTime) {
        auto* dartRb = sceneObjects_["Dart"]->GetComponent<GameObjectSystem::Rigidbody>();
        auto* dartTr = sceneObjects_["Dart"]->GetComponent<GameObjectSystem::Transform>();

        if (!dartRb || !dartTr) return;

        // 速度を取得
        DirectX::XMFLOAT3 velocity = dartRb->GetVelocity();

        // 位置を更新
        DirectX::XMFLOAT3 currentPos = dartTr->GetWorldPosition();
        currentPos.x += velocity.x * deltaTime;
        currentPos.y += velocity.y * deltaTime;
        currentPos.z += velocity.z * deltaTime;
        dartTr->SetPosition(currentPos);

        // 飛行中はダーツの向きを速度方向に合わせる
        UpdateDartRotation(dartTr, velocity);

        // ボードに到達したか判定 (Z座標で簡易判定)
        auto* boardTr = sceneObjects_["Board"]->GetComponent<GameObjectSystem::Transform>();
        DirectX::XMFLOAT3 boardPos = boardTr->GetWorldPosition();

        if (currentPos.z >= boardPos.z - 1.0f) {
            // ボードに刺さった処理
            OnDartHitBoard(currentPos);
        }
    }

    // ダーツの向きを速度方向に合わせる
    void UpdateDartRotation(GameObjectSystem::Transform* dartTr, const DirectX::XMFLOAT3& velocity) {
        // 速度ベクトルから回転を計算
        DirectX::XMVECTOR vel = DirectX::XMLoadFloat3(&velocity);
        float speed = DirectX::XMVectorGetX(DirectX::XMVector3Length(vel));

        if (speed > 0.1f) {  // 十分な速度がある場合のみ回転を更新
            DirectX::XMVECTOR forward = DirectX::XMVector3Normalize(vel);

            // Y軸周りの回転 (ヨー)
            float yaw = atan2f(velocity.x, velocity.z);

            // X軸周りの回転 (ピッチ)
            float horizontalDist = sqrtf(velocity.x * velocity.x + velocity.z * velocity.z);
            float pitch = -atan2f(velocity.y, horizontalDist);

            // オイラー角で設定 (度数法)
            dartTr->SetRotationEuler({
                DirectX::XMConvertToDegrees(pitch),
                DirectX::XMConvertToDegrees(yaw),
                0.0f
                });
        }
    }

    // ボードに刺さった時の処理
    void OnDartHitBoard(const DirectX::XMFLOAT3& hitPos) {
        DBG_INFO("Dart hit board at: " +
            std::to_string(hitPos.x) + ", " +
            std::to_string(hitPos.y) + ", " +
            std::to_string(hitPos.z));

        auto* dartRb = sceneObjects_["Dart"]->GetComponent<GameObjectSystem::Rigidbody>();

        // 物理演算を停止
        dartRb->SetVelocity(0.0f, 0.0f, 0.0f);
        dartRb->SetKinematic(true);
        dartRb->SetUseGravity(false);

        // TODO: 得点計算、エフェクト再生など

        // リセット用のフラグ (後でリセット処理を追加可能)
        // isThrown_ = false;
    }
};
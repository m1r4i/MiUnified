#pragma once
#include "../../GameObject.h"
#include "../Component.h"
#include <DirectXMath.h>

namespace GameObjectSystem {

    class Rigidbody : public Component {
    public:
        Rigidbody(float mass = 1.0f)
            : mass_(mass)
            , inverseMass_(mass > 0.0f ? 1.0f / mass : 0.0f)
            , useGravity_(true)
            , isKinematic_(false)
            , drag_(0.0f)
            , angularDrag_(0.05f)
            , gravityScale_(1.0f)
        {
            velocity_ = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f);
            angularVelocity_ = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f);
            force_ = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f);
            torque_ = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f);
        }

        virtual ~Rigidbody() override = default;

        void Init() override {
            // 初期化処理
        }

        void Update(float _deltaTime) override {
            if (isKinematic_ || inverseMass_ == 0.0f) {
                return;
            }

            float deltaTime = _deltaTime; // 仮の値、実際はGameObjectから取得

            // 重力を適用
            if (useGravity_) {
                DirectX::XMVECTOR gravity = DirectX::XMVectorSet(0.0f, -9.81f * gravityScale_, 0.0f, 0.0f);
                DirectX::XMVECTOR force = DirectX::XMLoadFloat3(&force_);
                force = DirectX::XMVectorAdd(force, DirectX::XMVectorScale(gravity, mass_));
                DirectX::XMStoreFloat3(&force_, force);
            }

            // 力から加速度を計算
            DirectX::XMVECTOR acceleration = DirectX::XMVectorScale(
                DirectX::XMLoadFloat3(&force_),
                inverseMass_
            );

            // 速度を更新
            DirectX::XMVECTOR vel = DirectX::XMLoadFloat3(&velocity_);
            vel = DirectX::XMVectorAdd(vel, DirectX::XMVectorScale(acceleration, deltaTime));

            // 空気抵抗を適用
            float dampingFactor = 1.0f / (1.0f + drag_ * deltaTime);
            vel = DirectX::XMVectorScale(vel, dampingFactor);

            DirectX::XMStoreFloat3(&velocity_, vel);

            // 角速度に空気抵抗を適用
            float angularDampingFactor = 1.0f / (1.0f + angularDrag_ * deltaTime);
            DirectX::XMVECTOR angVel = DirectX::XMLoadFloat3(&angularVelocity_);
            angVel = DirectX::XMVectorScale(angVel, angularDampingFactor);
            DirectX::XMStoreFloat3(&angularVelocity_, angVel);

            // 力とトルクをリセット
            force_ = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f);
            torque_ = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f);
        }

        void Release() override {
            // 解放処理
        }

        // 力を加える
        void AddForce(const DirectX::XMFLOAT3& force) {
            DirectX::XMVECTOR f = DirectX::XMLoadFloat3(&force_);
            f = DirectX::XMVectorAdd(f, DirectX::XMLoadFloat3(&force));
            DirectX::XMStoreFloat3(&force_, f);
        }

        void AddForce(float x, float y, float z) {
            AddForce(DirectX::XMFLOAT3(x, y, z));
        }

        // 衝撃的な力を加える（質量を無視）
        void AddImpulse(const DirectX::XMFLOAT3& impulse) {
            DirectX::XMVECTOR vel = DirectX::XMLoadFloat3(&velocity_);
            vel = DirectX::XMVectorAdd(vel, DirectX::XMLoadFloat3(&impulse));
            DirectX::XMStoreFloat3(&velocity_, vel);
        }

        // トルクを加える
        void AddTorque(const DirectX::XMFLOAT3& torque) {
            DirectX::XMVECTOR t = DirectX::XMLoadFloat3(&torque_);
            t = DirectX::XMVectorAdd(t, DirectX::XMLoadFloat3(&torque));
            DirectX::XMStoreFloat3(&torque_, t);
        }

        // Getter/Setter
        DirectX::XMFLOAT3 GetVelocity() const { return velocity_; }
        void SetVelocity(const DirectX::XMFLOAT3& vel) { velocity_ = vel; }
        void SetVelocity(float x, float y, float z) { velocity_ = DirectX::XMFLOAT3(x, y, z); }

        DirectX::XMFLOAT3 GetAngularVelocity() const { return angularVelocity_; }
        void SetAngularVelocity(const DirectX::XMFLOAT3& angVel) { angularVelocity_ = angVel; }

        float GetMass() const { return mass_; }
        void SetMass(float mass) {
            mass_ = mass;
            inverseMass_ = (mass > 0.0f) ? 1.0f / mass : 0.0f;
        }

        float GetDrag() const { return drag_; }
        void SetDrag(float drag) { drag_ = drag; }

        float GetAngularDrag() const { return angularDrag_; }
        void SetAngularDrag(float angularDrag) { angularDrag_ = angularDrag; }

        bool IsUseGravity() const { return useGravity_; }
        void SetUseGravity(bool use) { useGravity_ = use; }

        bool IsKinematic() const { return isKinematic_; }
        void SetKinematic(bool kinematic) { isKinematic_ = kinematic; }

        float GetGravityScale() const { return gravityScale_; }
        void SetGravityScale(float scale) { gravityScale_ = scale; }

    private:
        float mass_;                        // 質量
        float inverseMass_;                 // 逆質量（計算の最適化用）
        float drag_;                        // 空気抵抗
        float angularDrag_;                 // 回転の空気抵抗
        float gravityScale_;                // 重力スケール
        bool useGravity_;                   // 重力を使用するか
        bool isKinematic_;                  // キネマティック（物理演算の影響を受けない）

        DirectX::XMFLOAT3 velocity_;        // 速度
        DirectX::XMFLOAT3 angularVelocity_; // 角速度
        DirectX::XMFLOAT3 force_;           // 蓄積された力
        DirectX::XMFLOAT3 torque_;          // 蓄積されたトルク
    };

} // namespace GameObjectSystem
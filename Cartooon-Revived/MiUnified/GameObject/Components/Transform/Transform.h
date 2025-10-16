#pragma once
#include "../Component.h"

#include <DirectXMath.h>
#include <SimpleMath.h>

using DirectX::SimpleMath::Vector3;
using DirectX::SimpleMath::Quaternion;
using DirectX::XMMATRIX;
using DirectX::XMMatrixScaling;
using DirectX::XMMatrixRotationQuaternion;
using DirectX::XMMatrixTranslation;

namespace GameObjectSystem {
    class Transform : public Component {
    public:
        Vector3 position{ 0.0f };
        Vector3 rotationEuler{ 0.0f };   // オイラー角
        Vector3 scale{ 1.0f, 1.0f, 1.0f };

        // 回転はクォータニオンでも
        Quaternion rotationQuat = Quaternion::Identity;

        Transform* parent = nullptr;

        // キャッシュ
        mutable bool isDirty = true;
        mutable XMMATRIX cachedMatrix = DirectX::XMMatrixIdentity();

        void SetPosition(const Vector3& pos) { position = pos; MarkDirty(); }
        void SetRotationEuler(const Vector3& euler);
        void SetRotationQuat(const Quaternion& q);
        void SetScale(const Vector3& s) { scale = s; MarkDirty(); }

        XMMATRIX GetLocalMatrix() const;
        XMMATRIX GetWorldMatrix() const;
		Vector3 GetWorldPosition() const;
		Quaternion GetWorldRotation() const;
		Vector3 GetWorldScale() const;
    private:
        void MarkDirty() { isDirty = true; }
    };
}

#include "Transform.h"
#include <DirectXMath.h>

using namespace GameObjectSystem;
using namespace DirectX;

// オイラー角をクォータニオンに変換
void Transform::SetRotationEuler(const Vector3& eulerDeg) {
    rotationEuler = eulerDeg;

    const float toRad = DirectX::XM_PI / 180.0f;
    rotationQuat = Quaternion::CreateFromYawPitchRoll(
        eulerDeg.y * toRad, // Yaw
        eulerDeg.x * toRad, // Pitch
        eulerDeg.z * toRad  // Roll
    );

    MarkDirty();
}

void Transform::SetRotationQuat(const Quaternion& q) {
    rotationQuat = q;

    // DirectXMathを利用した安全な分解
    using namespace DirectX;
    XMVECTOR s, r, t;
    XMMatrixDecompose(&s, &r, &t, XMMatrixRotationQuaternion(q));
    XMFLOAT3 ang;
    XMStoreFloat3(&ang, XMQuaternionRotationRollPitchYawFromVector(r));
    rotationEuler = Vector3(ang.x, ang.y, ang.z);

    MarkDirty();
}


XMMATRIX Transform::GetLocalMatrix() const {
    if (!isDirty) {
        return cachedMatrix;
    }

    // スケーリング
    XMMATRIX S = XMMatrixScaling(scale.x, scale.y, scale.z);

    // 回転 (Quaternion)
    XMMATRIX R = XMMatrixRotationQuaternion(rotationQuat);

    // 平行移動
    XMMATRIX T = XMMatrixTranslation(position.x, position.y, position.z);

    cachedMatrix = S * R * T;
    isDirty = false;
    return cachedMatrix;
}

XMMATRIX Transform::GetWorldMatrix() const {
    XMMATRIX local = GetLocalMatrix();

    if (parent) {
        return local * parent->GetWorldMatrix();
    }
    return local;
}

Vector3 Transform::GetWorldPosition() const {
    XMMATRIX worldMatrix = GetWorldMatrix();
    XMFLOAT3 pos;
    XMStoreFloat3(&pos, worldMatrix.r[3]);
    return Vector3(pos.x, pos.y, pos.z);
}

Quaternion Transform::GetWorldRotation() const {
    if (parent) {
        return rotationQuat * parent->GetWorldRotation();
    }
    return rotationQuat;
}

Vector3 Transform::GetWorldScale() const {
    if (parent) {
        Vector3 parentScale = parent->GetWorldScale();
        return Vector3(scale.x * parentScale.x, scale.y * parentScale.y, scale.z * parentScale.z);
    }
    return scale;
}
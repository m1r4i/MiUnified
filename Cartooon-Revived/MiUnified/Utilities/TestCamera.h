#pragma once
#include <SimpleMath.h>
using namespace DirectX::SimpleMath;

class Camera
{
public:
    Camera()
        :position(0, 5, -100),
        target(0, 0, 0),
        up(0, 1, 0),
        fovY(DirectX::XM_PI / 4),
        aspect(16.0f / 9.0f),
        nearZ(0.1f),
        farZ(100000.0f)
    {
    }

    Matrix GetView() const
    {
        return Matrix::CreateLookAt(position, target, up);
    }

    Matrix GetProj() const
    {
        return Matrix::CreatePerspectiveFieldOfView(fovY, aspect, nearZ, farZ);
    }

    Matrix GetViewProj() const
    {
        return GetView() * GetProj();
    }

    Vector3 position;
    Vector3 target;
    Vector3 up;
    float fovY;
    float aspect;
    float nearZ;
    float farZ;
};

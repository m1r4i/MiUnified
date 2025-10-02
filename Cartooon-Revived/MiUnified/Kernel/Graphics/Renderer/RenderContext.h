#pragma once
#include "../../../Kernel/Shader/ShaderManager.h"
#include "../../../Kernel/Graphics/DDevice.h"

namespace GameObjectSystem {
    struct RenderContext {
        DX11Device::DDevice* pDDevice = nullptr;

        // Camera* mainCamera = nullptr;
        // LightManager* lights = nullptr;
    };
}
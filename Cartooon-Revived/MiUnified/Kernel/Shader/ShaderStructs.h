#pragma once
#include <d3d11.h>
#include <array>
#include <string_view>

#include "../../Utilities/ComPtr.h"

namespace Shader {

    enum class ShaderType {
        VERTEX_SHADER,
        PIXEL_SHADER,
        GEOMETRY_SHADER,
        HULL_SHADER,
        DOMAIN_SHADER,
        COMPUTE_SHADER
    };

    struct ShaderBlob {
        ShaderType type;
        ComPtr<ID3DBlob> blob;
    };

    enum class VertexShaderLayouts {
        BASIC_3D = 0,
        SPRITE = 1,
        // ‚±‚±‚É’Ç‰Á‚·‚ê‚ÎOK
        LAYOUTMAX
    };
}

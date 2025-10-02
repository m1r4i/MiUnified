#pragma once
#include <array>
#include <cstdint>
#include <d3d11.h>

namespace Shader::LayoutPresets {

    // 各レイアウトはそのまま定義（サイズが違ってOK）
    constexpr std::array<D3D11_INPUT_ELEMENT_DESC, 3> BASIC_3D = { {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    } };

    constexpr std::array<D3D11_INPUT_ELEMENT_DESC, 2> SPRITE = { {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    } };

    // 異なる長さの配列をまとめるための「ビュー」
    struct LayoutView {
        const D3D11_INPUT_ELEMENT_DESC* data;
        UINT count;
    };

    // std::array から LayoutView を作るヘルパ
    template <size_t N>
    constexpr LayoutView view(const std::array<D3D11_INPUT_ELEMENT_DESC, N>& a) {
        return { a.data(), static_cast<UINT>(N) };
    }

    // 一覧（enum と組にしてもOK）
    constexpr std::array<LayoutView, 2> ALL = {
        view(BASIC_3D),
        view(SPRITE),
    };

} // namespace Shader::LayoutPresets

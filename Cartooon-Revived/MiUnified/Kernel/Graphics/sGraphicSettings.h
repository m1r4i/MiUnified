/* 
* GraphicSettings.h
* グラフィック設定を管理するクラス
* ゲームのカセットのようにRendererの設定を切り替えられるようにすることを想定
* 設定をコピーして一部変更して再利用を想定しているためムーブは禁止
*/

#pragma once
#include <SimpleMath.h>
#include <d3d11.h>

struct GraphicSettings {
    // コピーはOK
    GraphicSettings(const GraphicSettings&) = default;
    GraphicSettings& operator=(const GraphicSettings&) = default;

    // ムーブは禁止
    GraphicSettings(GraphicSettings&&) = delete;
    GraphicSettings& operator=(GraphicSettings&&) = delete;

	GraphicSettings() {
		InitDefault();
	}
	~GraphicSettings() = default;

    bool vsyncEnabled_ = false;
    int resolutionWidth_ = 1920;
    int resolutionHeight_ = 1080;
    bool fullscreen_ = false;

    // ビューポート設定
    D3D11_VIEWPORT viewport_ = { 0, 0, 1920.0f, 1080.0f, 0.0f, 1.0f };

    // 深度ステンシル
    D3D11_DEPTH_STENCIL_DESC depthStencilDesc_ = {};
    D3D11_BLEND_DESC blendDesc_ = {};

    DXGI_FORMAT backBufferFormat_ = DXGI_FORMAT_R8G8B8A8_UNORM;
    DXGI_FORMAT depthBufferFormat_ = DXGI_FORMAT_D24_UNORM_S8_UINT;

    // 初期化関数
    void InitDefault()
    {
        viewport_.TopLeftX = 0;
        viewport_.TopLeftY = 0;
        viewport_.Width = static_cast<float>(resolutionWidth_);
        viewport_.Height = static_cast<float>(resolutionHeight_);
        viewport_.MinDepth = 0.0f;
        viewport_.MaxDepth = 1.0f;

        ZeroMemory(&depthStencilDesc_, sizeof(depthStencilDesc_));
        depthStencilDesc_.DepthEnable = TRUE;
        depthStencilDesc_.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        depthStencilDesc_.DepthFunc = D3D11_COMPARISON_LESS;

        ZeroMemory(&blendDesc_, sizeof(blendDesc_));
        blendDesc_.RenderTarget[0].BlendEnable = FALSE;
        blendDesc_.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    }

	void SetWidth(int _width) {
		resolutionWidth_ = _width;
		viewport_.Width = static_cast<float>(_width);
	}

	void SetHeight(int _height) {
		resolutionHeight_ = _height;
		viewport_.Height = static_cast<float>(_height);
	}

	void SetResolution(int _width, int _height) {
		SetWidth(_width);
		SetHeight(_height);
	}

	void SetFullscreen(bool _fullscreen) {
		fullscreen_ = _fullscreen;
	}

	void SetVSync(bool _vsync) {
		vsyncEnabled_ = _vsync;
	}

	void SetBackBufferFormat(DXGI_FORMAT _format) {
		backBufferFormat_ = _format;
	}

	void SetDepthBufferFormat(DXGI_FORMAT _format) {
		depthBufferFormat_ = _format;
	}

	void SetViewport(const D3D11_VIEWPORT& _vp) {
		viewport_ = _vp;
	}

	bool operator==(const GraphicSettings& other) const {
		return vsyncEnabled_ == other.vsyncEnabled_ &&
			resolutionWidth_ == other.resolutionWidth_ &&
			resolutionHeight_ == other.resolutionHeight_ &&
			fullscreen_ == other.fullscreen_ &&
			viewport_.TopLeftX == other.viewport_.TopLeftX &&
			viewport_.TopLeftY == other.viewport_.TopLeftY &&
			viewport_.Width == other.viewport_.Width &&
			viewport_.Height == other.viewport_.Height &&
			viewport_.MinDepth == other.viewport_.MinDepth &&
			viewport_.MaxDepth == other.viewport_.MaxDepth &&
			depthStencilDesc_.DepthEnable == other.depthStencilDesc_.DepthEnable &&
			depthStencilDesc_.DepthWriteMask == other.depthStencilDesc_.DepthWriteMask &&
			depthStencilDesc_.DepthFunc == other.depthStencilDesc_.DepthFunc &&
			blendDesc_.RenderTarget[0].BlendEnable == other.blendDesc_.RenderTarget[0].BlendEnable &&
			blendDesc_.RenderTarget[0].RenderTargetWriteMask == other.blendDesc_.RenderTarget[0].RenderTargetWriteMask &&
			backBufferFormat_ == other.backBufferFormat_ &&
			depthBufferFormat_ == other.depthBufferFormat_;
	}
};

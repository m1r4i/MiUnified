#include "../../../Logger/DebugLog.h"
#include "RenderTarget.h"


#include <stdexcept>
#include <DirectXMath.h>

using namespace DX11Device::GraphicResources;

RenderTarget::RenderTarget(ID3D11Device* _device, int _width, int _height) {
	this->width_ = _width;
	this->height_ = _height;

	// レンダーターゲットテクスチャの作成
	D3D11_TEXTURE2D_DESC renderTargetDesc = {};
	renderTargetDesc.Width = _width;
	renderTargetDesc.Height = _height;
	renderTargetDesc.MipLevels = 1;
	renderTargetDesc.ArraySize = 1;
	renderTargetDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	renderTargetDesc.SampleDesc.Count = 1;
	renderTargetDesc.Usage = D3D11_USAGE_DEFAULT;
	renderTargetDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

	HRESULT hr = _device->CreateTexture2D(&renderTargetDesc, nullptr, &renderTargetTexture_);
	if (FAILED(hr)) {
		DBG_ERROR("Failed to create render target texture.");
		throw std::runtime_error("Failed to create render target texture.");
	}

	// レンダーターゲットビューの作成
	hr = _device->CreateRenderTargetView(renderTargetTexture_.Get(), nullptr, &renderTargetView_);
	if (FAILED(hr)) {
		DBG_ERROR("Failed to create render target view.");
		throw std::runtime_error("Failed to create render target view.");
	}

	// 深度ステンシルテクスチャの作成
	D3D11_TEXTURE2D_DESC depthStencilDesc = {};
	depthStencilDesc.Width = _width;
	depthStencilDesc.Height = _height;
	depthStencilDesc.MipLevels = 1;
	depthStencilDesc.ArraySize = 1;
	depthStencilDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthStencilDesc.SampleDesc.Count = 1;
	depthStencilDesc.Usage = D3D11_USAGE_DEFAULT;
	depthStencilDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

	hr = _device->CreateTexture2D(&depthStencilDesc, nullptr, &depthStencilTexture_);
	if (FAILED(hr)) {
		DBG_ERROR("Failed to create depth stencil texture.");
		throw std::runtime_error("Failed to create depth stencil texture.");
	}

	// 深度ステンシルビューの作成
	hr = _device->CreateDepthStencilView(depthStencilTexture_.Get(), nullptr, &depthStencilView_);
	if (FAILED(hr)) {
		DBG_ERROR("Failed to create depth stencil view.");
		throw std::runtime_error("Failed to create depth stencil view.");
	}
}

void RenderTarget::ClearRenderTarget(ID3D11DeviceContext* ctx, const DirectX::XMFLOAT4 clearColor) {
	if (!ctx) {
		DBG_ERROR("Device context cannot be null.");
		throw std::invalid_argument("Device context cannot be null.");
	}
	if (!renderTargetView_ || !depthStencilView_) {
		DBG_ERROR("Render target view or depth stencil view is not initialized.");
		throw std::runtime_error("Render target view or depth stencil view is not initialized.");
	}
	if (width_ <= 0 || height_ <= 0) {
		DBG_ERROR("Render target width and height must be greater than zero.");
		throw std::runtime_error("Render target width and height must be greater than zero.");
	}
	if (clearColor.x < 0.0f || clearColor.x > 1.0f ||
		clearColor.y < 0.0f || clearColor.y > 1.0f ||
		clearColor.z < 0.0f || clearColor.z > 1.0f ||
		clearColor.w < 0.0f || clearColor.w > 1.0f) {
		DBG_ERROR("Clear color components must be in the range [0.0, 1.0].");
		throw std::out_of_range("Clear color components must be in the range [0.0, 1.0].");
	}
	FLOAT clearColorArr[4] = { clearColor.x, clearColor.y, clearColor.z, clearColor.w };
	// レンダーターゲットビューのクリア
	ctx->ClearRenderTargetView(renderTargetView_.Get(), clearColorArr);
	// 深度ステンシルビューのクリア
	ctx->ClearDepthStencilView(depthStencilView_.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}

RenderTarget::~RenderTarget() {
	renderTargetTexture_.Reset();
	renderTargetView_.Reset();
	depthStencilTexture_.Reset();
	depthStencilView_.Reset();
}
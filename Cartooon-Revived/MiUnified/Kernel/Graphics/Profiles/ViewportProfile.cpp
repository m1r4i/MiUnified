#include "../../../Logger/DebugLog.h"
#include "ViewportProfile.h"

#include <stdexcept>

using namespace DX11Device::Profiles;

ViewportProfile::ViewportProfile(const ViewportProfileDesc& _desc)
	: desc_(_desc) {
	if (_desc.width <= 0 || _desc.height <= 0) {
		DBG_ERROR("Viewport width and height must be greater than zero.");
		throw std::invalid_argument("Viewport width and height must be greater than zero.");
	}
}

D3D11_VIEWPORT ViewportProfile::ToD3DViewport() const {
	D3D11_VIEWPORT viewport = {};
	viewport.TopLeftX = desc_.x;
	viewport.TopLeftY = desc_.y;
	viewport.Width = desc_.width;
	viewport.Height = desc_.height;
	viewport.MinDepth = desc_.minDepth;
	viewport.MaxDepth = desc_.maxDepth;
	return viewport;
}

void ViewportProfile::Bind(ID3D11DeviceContext* _ctx) const {
	if (!_ctx) {
		DBG_ERROR("Device context cannot be null.");
		throw std::invalid_argument("Device context cannot be null.");
	}

	D3D11_VIEWPORT viewport = ToD3DViewport();
	_ctx->RSSetViewports(1, &viewport);

	if (desc_.enableScissor) {
		_ctx->RSSetScissorRects(1, &desc_.scissorRect);
	}
	else {
		RECT emptyRect = { 0, 0, 0, 0 };
		_ctx->RSSetScissorRects(1, &emptyRect);
	}
}
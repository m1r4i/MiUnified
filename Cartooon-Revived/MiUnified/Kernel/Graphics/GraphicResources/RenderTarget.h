#pragma once

#include <d3d11.h>
#include <DirectXMath.h> 

#include "../../../Utilities/ComPtr.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace DX11Device {
	namespace GraphicResources {
		class RenderTarget {
		public:
			/// <summary>
			/// レンダーターゲットの作成
			/// </summary>
			RenderTarget(ID3D11Device* _device, int _width, int _height);

			/// <summary>
			/// レンダーターゲットの破棄
			/// </summary>
			~RenderTarget();

			/// <summary>
			/// レンダーターゲットを取得
			/// </summary>
			ID3D11RenderTargetView* GetRenderTargetView() const { return renderTargetView_.Get(); }

			/// <summary>
			/// 深度ステンシルビューを取得
			/// </summary>
			ID3D11DepthStencilView* GetDepthStencilView() const { return depthStencilView_.Get(); }

			/// <summary>
			/// レンダーターゲットのテクスチャを取得
			/// </summary>
			ID3D11Texture2D* GetRenderTargetTexture() const { return renderTargetTexture_.Get(); }

			/// <summary>
			/// 深度ステンシルテクスチャを取得
			/// </summary>
			ID3D11Texture2D* GetDepthStencilTexture() const { return depthStencilTexture_.Get(); }

			/// <summary>
			/// レンダーターゲットの幅を取得
			/// </summary>
			int GetWidth() const { return width_; }

			/// <summary>
			/// レンダーターゲットの高さを取得
			/// /// </summary>
			int GetHeight() const { return height_; }

			/// <summary>
			/// レンダーターゲットと深度ステンシルをクリア
			/// </summary>
			void ClearRenderTarget(ID3D11DeviceContext* _ctx, const DirectX::XMFLOAT4 _col);
		private:
			int width_;
			int height_;

			ComPtr<ID3D11Texture2D> renderTargetTexture_;
			ComPtr<ID3D11RenderTargetView> renderTargetView_;
			ComPtr<ID3D11Texture2D> depthStencilTexture_;
			ComPtr<ID3D11DepthStencilView> depthStencilView_;
		};
	}
};
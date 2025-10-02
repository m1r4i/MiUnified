// RenderTargetContext.h
#pragma once
#include "../../../../MiUnified/Logger/DebugLog.h"

#include <d3d11.h>
#include <DirectXMath.h>
#include <memory>
#include "../../../Utilities/ComPtr.h"
#include "../GraphicResources/RenderTarget.h"
#include "../Profiles/ViewportProfile.h"

namespace DX11Device {
    namespace GraphicResources {

        class RenderTargetContext {
        public:
            RenderTargetContext(
                ID3D11Device* device,
                const Profiles::ViewportProfileDesc& vpDesc,
                int width,
                int height)
            {
                // レンダーターゲット作成
                renderTarget_ = std::make_shared<RenderTarget>(device, width, height);

                // ビューポート作成
                viewport_ = std::make_shared<Profiles::ViewportProfile>(vpDesc);

                // RS ステート作成
                D3D11_RASTERIZER_DESC rsDesc{};
                rsDesc.FillMode = D3D11_FILL_SOLID;
                rsDesc.CullMode = D3D11_CULL_NONE;   // 背面カリングOFF（動作確認用）
                rsDesc.DepthClipEnable = TRUE;
                device->CreateRasterizerState(&rsDesc, &rsState_);

                // 深度ステート作成
                D3D11_DEPTH_STENCIL_DESC dsDesc{};
                dsDesc.DepthEnable = TRUE;
                dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
                dsDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
                device->CreateDepthStencilState(&dsDesc, &dsState_);
            }

            void Bind(ID3D11DeviceContext* ctx)
            {
                // OM にセット
                ID3D11RenderTargetView* rtv = renderTarget_->GetRenderTargetView();
                ID3D11DepthStencilView* dsv = renderTarget_->GetDepthStencilView();
                ctx->OMSetRenderTargets(1, &rtv, dsv);

                // ビューポート
                viewport_->Bind(ctx);

                // RS / DS ステート適用
                ctx->RSSetState(rsState_.Get());
                ctx->OMSetDepthStencilState(dsState_.Get(), 0);
            }

            void Clear(ID3D11DeviceContext* ctx, const DirectX::XMFLOAT4& color)
            {
                renderTarget_->ClearRenderTarget(ctx, color);
            }

            std::shared_ptr<RenderTarget> GetRenderTarget() const { return renderTarget_; }

        private:
            std::shared_ptr<RenderTarget> renderTarget_;
            std::shared_ptr<Profiles::ViewportProfile> viewport_;
            Microsoft::WRL::ComPtr<ID3D11RasterizerState> rsState_;
            Microsoft::WRL::ComPtr<ID3D11DepthStencilState> dsState_;
        };

    }
}

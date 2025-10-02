#include "WidgetRenderer.h"
#include "../../../../MiUnified/Kernel/Shader/ShaderManager.h"
#include "../../../../MiUnified/Kernel/Graphics/Ultralight/UltralightSystem.h"
#include "../../../../MiUnified/Kernel/Graphics/Renderer/RenderContext.h"
#include "../../../../MiUnified/GameObject/Resource/MeshBuffer.h"
#include "../../../../ProjectDefine.h"

using namespace DirectX;
using namespace DirectX::SimpleMath;
using namespace GameObjectSystem::Renderer;

// -------------------------
// 頂点構造体（位置＋UV）
// -------------------------
struct SpriteVertex {
    Vector3 pos; // 頂点位置
    Vector2 uv;  // テクスチャ座標
};

// -------------------------
// 単純な四角形メッシュを生成
// -------------------------
inline std::shared_ptr<GameObjectSystem::Resource::MeshBuffer>
CreateQuad(GameObjectSystem::RenderContext& _rc) {
    SpriteVertex vertices[4] = {
        { {-1.0f,  1.0f, 0.0f}, {0.0f, 1.0f} }, // 左上 → UV(0,1)
        { { 1.0f,  1.0f, 0.0f}, {1.0f, 1.0f} }, // 右上 → UV(1,1)
        { {-1.0f, -1.0f, 0.0f}, {0.0f, 0.0f} }, // 左下 → UV(0,0)
        { { 1.0f, -1.0f, 0.0f}, {1.0f, 0.0f} }, // 右下 → UV(1,0)
    };
    uint32_t indices[6] = { 0, 1, 2, 2, 1, 3 };

    GameObjectSystem::Resource::MeshBuffer::Description desc{};
    desc.pVtx = vertices;
    desc.vtxSize = sizeof(SpriteVertex);
    desc.vtxCount = 4;
    desc.isWrite = false;
    desc.pIdx = indices;
    desc.idxSize = sizeof(uint32_t);
    desc.idxCount = 6;
    desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;

    return std::make_shared<GameObjectSystem::Resource::MeshBuffer>(desc, _rc);
}

std::shared_ptr<GameObjectSystem::Resource::MeshBuffer>
WidgetRenderer::quad_ = nullptr;

// -------------------------
// コンストラクタ
// -------------------------
WidgetRenderer::WidgetRenderer(std::string _path, RenderContext& _ctx)
    : htmlPath_(_path), ctx_(_ctx) {

    // 初期テクスチャを作成
    CreateTexture((uint32_t)sizePx_.x, (uint32_t)sizePx_.y);

    // Ultralight View 設定
    ultralight::ViewConfig cfg;
    cfg.is_accelerated = false;   // GPUアクセラレーション無効（ソフトウェア描画）
    cfg.is_transparent = true;    // 背景透過

    view_ = UltralightSystem::Renderer()->CreateView(
        (uint32_t)sizePx_.x, (uint32_t)sizePx_.y, cfg, nullptr);

    // HTML を読み込み
    view_->LoadURL(NormalizeURL(htmlPath_).c_str());

    UltralightSystem::Renderer()->Update();
    UltralightSystem::Renderer()->Render();
}

// -------------------------
// サイズ変更
// -------------------------
void WidgetRenderer::SetSizePx(float w, float h) {
    sizePx_ = { w, h };

    if (view_) {
        view_->Resize((uint32_t)w, (uint32_t)h);
        UltralightSystem::Renderer()->Update(); // レンダラ更新
    }

    // DirectX テクスチャもリサイズ
    CreateTexture((uint32_t)w, (uint32_t)h);
}

// -------------------------
// テクスチャ作成
// -------------------------
void WidgetRenderer::CreateTexture(uint32_t w, uint32_t h) {
    tex_.Reset();
    srv_.Reset();

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = w;
    desc.Height = h;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;   // BGRA8 フォーマット
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    ctx_.pDDevice->GetDevice()->CreateTexture2D(&desc, nullptr, &tex_);
    ctx_.pDDevice->GetDevice()->CreateShaderResourceView(tex_.Get(), nullptr, srv_.GetAddressOf());
}

// -------------------------
// 描画キュー登録
// -------------------------
void WidgetRenderer::Submit(RenderQueue& _queue, RenderContext& _ctx) {
    if (!quad_)
        quad_ = CreateQuad(_ctx);

    // ピクセル座標 → NDC (-1〜1)
    float ndcX = (posPx_.x / WINDOW_WIDTH) * 2.0f - 1.0f;
    float ndcY = 1.0f - (posPx_.y / WINDOW_HEIGHT) * 2.0f; // Y軸反転
    float scaleX = (sizePx_.x / WINDOW_WIDTH);
    float scaleY = (sizePx_.y / WINDOW_HEIGHT);

    Matrix world = Matrix::CreateScale(scaleX, scaleY, 0.5f) *
        Matrix::CreateTranslation(ndcX, ndcY, 0.0f);

    // Ultralight から描画結果を取得してテクスチャに転送
    auto bmpSurf = static_cast<ultralight::BitmapSurface*>(view_->surface());
    if (!bmpSurf) return;
    auto bmp = bmpSurf->bitmap();
    if (!bmp) return;

    bmp->LockPixels();

    D3D11_BOX box = {};
    box.left = 0;
    box.top = 0;
    box.front = 0;
    box.right = bmp->width();
    box.bottom = bmp->height();
    box.back = 1;

    UINT rowPitch = (UINT)bmp->row_bytes();      // 1行のバイト数
    UINT slicePitch = rowPitch * bmp->height();    // 全データサイズ

    _ctx.pDDevice->GetContext()->UpdateSubresource(
        tex_.Get(), 0, &box,
        bmp->raw_pixels(), rowPitch, slicePitch
    );

    bmp->UnlockPixels();

    // RenderQueue に描画コマンドを追加
    _queue.AddMesh(
        { quad_,0 }, {}, world, false,
        [srv = srv_.Get()](const RenderQueue::RenderCommand& cmd, RenderContext& rc) {
            auto& sm = Shader::ShaderManager::getInstance();
            auto* ctx = rc.pDDevice->GetContext().Get();
            if (!ctx) return;

            // 頂点シェーダ定数バッファ更新
            struct VSConstants { DirectX::SimpleMath::Matrix world; };
            VSConstants cb; cb.world = cmd.worldMatrix.Transpose();
            sm.UpdateVertexConstantBuffer(&cb, sizeof(cb));
            sm.BindVertexConstantBuffer(0);

            // テクスチャとサンプラを設定
            ctx->PSSetShaderResources(0, 1, &srv);
            sm.BindDefaultSamplerPS(0);

            // メッシュをバインドして描画
            UINT stride = sizeof(SpriteVertex);
            UINT offset = 0;
            ID3D11Buffer* vb = cmd.meshBuffer->GetVertexBuffer();
            ID3D11Buffer* ib = cmd.meshBuffer->GetIndexBuffer();
            ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
            ctx->IASetIndexBuffer(ib, DXGI_FORMAT_R32_UINT, 0);
            ctx->DrawIndexed(cmd.meshBuffer->GetDesc().idxCount, 0, 0);
        }
    );
}

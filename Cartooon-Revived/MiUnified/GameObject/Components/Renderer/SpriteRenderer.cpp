#include "SpriteRenderer.h"
#include "../../../../MiUnified/Kernel/Shader/ShaderManager.h"
#include "../../../../MiUnified/GameObject/Resource/MeshBuffer.h"
#include "../../../../MiUnified/Kernel/Graphics/Renderer/RenderContext.h" 
#include "../../../../ProjectDefine.h"

using namespace DirectX;
using namespace DirectX::SimpleMath;
using namespace GameObjectSystem::Renderer;

struct SpriteVertex {
        Vector3 pos;
        Vector2 uv;
};


inline std::shared_ptr<GameObjectSystem::Resource::MeshBuffer> CreateQuad(GameObjectSystem::RenderContext& rc) {
    // 左手座標系に
    SpriteVertex vertices[4] = {
        { {-1.0f,  1.0f, 0.0f}, {0.0f, 0.0f} }, // 左上
        { { 1.0f,  1.0f, 0.0f}, {1.0f, 0.0f} }, // 右上
        { {-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f} }, // 左下
        { { 1.0f, -1.0f, 0.0f}, {1.0f, 1.0f} }, // 右下
    };

    uint32_t indices[6] = {
        0, 2, 1,
        1, 2, 3 
    };


    GameObjectSystem::Resource::MeshBuffer::Description desc{};
    desc.pVtx = vertices;               // 頂点配列へのポインタ
    desc.vtxSize = sizeof(SpriteVertex);
    desc.vtxCount = 4;
    desc.isWrite = false;
    desc.pIdx = indices;                // インデックス配列へのポインタ
    desc.idxSize = sizeof(uint32_t);
    desc.idxCount = 6;
    desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;

    auto mesh = std::make_shared<GameObjectSystem::Resource::MeshBuffer>(desc, rc);

    return mesh;
}


std::shared_ptr<GameObjectSystem::Resource::MeshBuffer>
GameObjectSystem::Renderer::SpriteRenderer::quad = nullptr;

void SpriteRenderer::Submit(RenderQueue& queue, RenderContext& ctx) {
    if(!quad)
        quad = CreateQuad(ctx);

    // px → NDC に変換
    float ndcX = (m_posPx.x / WINDOW_WIDTH) * 2.0f - 1.0f;
    float ndcY = 1.0f - (m_posPx.y / WINDOW_HEIGHT) * 2.0f; // Yは逆
    float scaleX = (m_sizePx.x / WINDOW_WIDTH) * 2.0f;
    float scaleY = (m_sizePx.y / WINDOW_HEIGHT) * 2.0f;

    using namespace DirectX::SimpleMath;
    Matrix world = Matrix::CreateScale(scaleX, scaleY, 1.0f) *
        Matrix::CreateTranslation(ndcX, ndcY, 0.0f);

    queue.AddMesh(
        { quad, 0 }, {}, world, false,
        [srv = m_texture](const RenderQueue::RenderCommand& cmd, RenderContext& rc) {
            auto& sm = Shader::ShaderManager::getInstance();
            auto* ctx = rc.pDDevice->GetContext().Get();
            if (!ctx) return;

            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

            struct VSConstants { DirectX::SimpleMath::Matrix world; };
            VSConstants cb;
            cb.world = cmd.worldMatrix.Transpose();

            sm.UpdateVertexConstantBuffer(&cb, sizeof(cb));
            sm.BindVertexConstantBuffer(0);

            if (srv) ctx->PSSetShaderResources(0, 1, &srv);
            else {
                ID3D11ShaderResourceView* nullSRV = nullptr;
                ctx->PSSetShaderResources(0, 1, &nullSRV);
            }
            sm.BindDefaultSamplerPS(0);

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

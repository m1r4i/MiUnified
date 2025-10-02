#include "../../../Logger/DebugLog.h"
#define _WINSOCKAPI_

#include "ModelRenderer.h"
#include "../../../../MiUnified/Kernel/Graphics/Renderer/RenderQueue.h"
#include "../../../../MiUnified/Kernel/Graphics/Renderer/RenderContext.h"
#include "../../../../MiUnified/Kernel/Shader/ShaderManager.h"
#include "../../../../MiUnified/GameObject/GameObject.h"
#include "../../../../MiUnified/GameObject/DataSet/Model/ModelData.h"
#include "../../../../MiUnified/GameObject/DataSet/Texture/Texture.h"
#include "../../../../MiUnified/GameObject/Components/Transform/Transform.h"
#include "../../../../MiUnified/GameObject/Resource/MeshBuffer.h"
#include "../../../../MiUnified/Utilities/TestCamera.h"

#include "../../../../ProjectDefine.h"

#include <SimpleMath.h>

using namespace GameObjectSystem::Renderer;

class GameObjectSystem::GameObject;

void ModelRenderer::Submit(RenderQueue& _queue, RenderContext& _ctx) {

    if (!m_model) {
        DBG_ERROR("Model is null in ModelRenderer::Submit");
        return;
    }


    // オブジェクトのワールド変換行列を取得
    GameObjectSystem::Transform* transform = owner_->GetComponent<GameObjectSystem::Transform>();
    DirectX::SimpleMath::Matrix objectWorldMatrix;
    if (transform) {
        objectWorldMatrix = transform->GetWorldMatrix();
    }
    else {
        objectWorldMatrix = DirectX::SimpleMath::Matrix::Identity;
    }

    auto& meshes = m_model->GetMeshes();
    auto& materials = m_model->GetMaterials();


    for (size_t i = 0; i < meshes.size(); i++) {
        const auto& mesh = meshes[i];

        if (mesh.mesh) {
            auto desc = mesh.mesh->GetDesc();
        }

        // マテリアルIDの範囲チェック
        if (mesh.materialID >= materials.size()) {
            continue;
        }

        const auto& mat = materials[mesh.materialID];

        // 注意：メッシュのローカル変換は既にModelData::LoadMeshesFromNodesで
        // 頂点データに適用済みなので、ここではオブジェクトのワールド変換のみを適用
        _queue.AddMesh(mesh, mat, objectWorldMatrix, false,
            [i](const RenderQueue::RenderCommand& cmd, RenderContext& rc) {

                if (!cmd.meshBuffer) {
                    DBG_ERROR("MeshBuffer is null in render command");
                    return;
                }

                auto* ctx = rc.pDDevice->GetContext().Get();
                if (!ctx) {
                    DBG_ERROR("D3D11 DeviceContext is null");
                    return;
                }

                auto& sm = Shader::ShaderManager::getInstance();

                // シェーダーの設定状況を確認
                ID3D11VertexShader* currentVS = nullptr;
                ID3D11PixelShader* currentPS = nullptr;
                ctx->VSGetShader(&currentVS, nullptr, nullptr);
                ctx->PSGetShader(&currentPS, nullptr, nullptr);

                if (currentVS) currentVS->Release();
                if (currentPS) currentPS->Release();

                // トポロジ設定
                ctx->IASetPrimitiveTopology(cmd.meshBuffer->GetDesc().topology);

                // VS 定数バッファ
                Camera cam;
                cam.position = { 0, 10, -80 };
                cam.target = { 0, 2, 0 };
                cam.aspect = static_cast<float>(WINDOW_WIDTH) / WINDOW_HEIGHT;

                struct VSConstants {
                    DirectX::SimpleMath::Matrix world;
                    DirectX::SimpleMath::Matrix viewProj;
                };

                VSConstants cb;
                // メッシュのローカル変換は既に頂点データに適用済みなので、
                // ここではオブジェクトのワールド変換のみを設定
                cb.world = cmd.worldMatrix.Transpose();
                cb.viewProj = (cam.GetView() * cam.GetProj()).Transpose();

                sm.UpdateVertexConstantBuffer(&cb, sizeof(cb));
                sm.BindVertexConstantBuffer(0);

                // PS 定数バッファ
                if (cmd.material) {
                    struct MaterialCB {
                        DirectX::XMFLOAT4 diffuse;
                        DirectX::XMFLOAT4 ambient;
                        DirectX::XMFLOAT4 specular;
                        DirectX::XMFLOAT4 hasTexture;
                    };

                    MaterialCB pcb;
                    pcb.diffuse = cmd.material->diffuse;
                    pcb.ambient = cmd.material->ambient;
                    pcb.specular = cmd.material->specular;
                    pcb.hasTexture = cmd.material->texture ? DirectX::XMFLOAT4(1.0f, 0.0f, 0.0f, 0.0f)
                        : DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);

                    sm.UpdatePixelConstantBuffer(&pcb, sizeof(MaterialCB));
                    sm.BindPixelConstantBuffer(0);

                    // テクスチャ設定
                    if (cmd.material->texture) {
                        if (auto* srv = cmd.material->texture->GetSRV()) {
                            ctx->PSSetShaderResources(0, 1, &srv);
                        }
                        else {
                            ID3D11ShaderResourceView* nullSRV = nullptr;
                            ctx->PSSetShaderResources(0, 1, &nullSRV);
                        }
                    }
                    else {
                        ID3D11ShaderResourceView* nullSRV = nullptr;
                        ctx->PSSetShaderResources(0, 1, &nullSRV);
                    }
                }
                else {
                }

                // サンプラ設定
                sm.BindDefaultSamplerPS(0);

                // VB/IB設定
                UINT stride = sizeof(GameObjectSystem::DataSet::ModelData::Vertex);
                UINT offset = 0;
                ID3D11Buffer* vb = cmd.meshBuffer->GetVertexBuffer();

                if (!vb) {
                    return;
                }

                ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);

                ID3D11Buffer* ib = cmd.meshBuffer->GetIndexBuffer();
                if (ib) {
                    ctx->IASetIndexBuffer(ib, DXGI_FORMAT_R32_UINT, 0);

                    UINT indexCount = cmd.meshBuffer->GetDesc().idxCount;
                    ctx->DrawIndexed(indexCount, 0, 0);
                }
                else {
                    UINT vertexCount = cmd.meshBuffer->GetDesc().vtxCount;
                    ctx->Draw(vertexCount, 0);
                }

            }
        );
    }

}
#include "../../../Logger/DebugLog.h"
#include "../../../Utilities/CharConvert.h"
#include "ModelData.h"
#include "../../Resource/MeshBuffer.h"
#include "../../Resource/TextureManager.h"

#define _WINSOCKAPI_
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/Importer.hpp>
#include <assimp/cimport.h>
#include <stack>

using namespace GameObjectSystem::DataSet;
using namespace DirectX;
using namespace DirectX::SimpleMath;



ModelData::ModelData()
    : filepath(nullptr)
{
}

ModelData::~ModelData()
{
    if (filepath) {
        delete[] filepath;
    }
}

bool ModelData::Load(const char* file, GameObjectSystem::RenderContext& rctx,
    float scaleBase, bool flip, bool simple) {
    Assimp::Importer importer;

    if (!rctx.pDDevice) {
        DBG_ERROR("RenderContext.pDDevice is null!");
        return false;
    }

    unsigned int flags = aiProcess_Triangulate | aiProcess_GenNormals | aiProcess_JoinIdenticalVertices;
    if (flip) {
        flags |= aiProcess_FlipUVs;
    }

    const aiScene* scene = importer.ReadFile(file, flags);
    if (!scene || !scene->mRootNode) {
        DBG_ERROR("Assimp failed to load: " + std::string(file));
        return false;
    }

    DBG_INFO("Loading model: " + std::string(file));
    DBG_INFO("Scene info - Meshes: " + std::to_string(scene->mNumMeshes) +
        ", Materials: " + std::to_string(scene->mNumMaterials) +
        ", Nodes: " + std::to_string(CountNodes(scene->mRootNode)));

    // ファイルパスを保持
    if (filepath) delete[] filepath;
    filepath = new char[strlen(file) + 1];
    strcpy_s(filepath, strlen(file) + 1, file);

    // === マテリアル読み込み ===
    LoadMaterials(scene, file, rctx);

    // === ノードツリーを走査してメッシュを収集 ===
    LoadMeshesFromNodes(scene, scene->mRootNode, Matrix::Identity, rctx, scaleBase);

    DBG_INFO("Model loaded successfully: " + std::string(file));
    DBG_INFO("Final counts - Meshes: " + std::to_string(m_meshes.size()) +
        ", Materials: " + std::to_string(m_materials.size()));
    return true;
}

void ModelData::LoadMaterials(const aiScene* scene, const char* file, GameObjectSystem::RenderContext& rctx) {
    m_materials.clear();
    GameObjectSystem::Resource::TextureManager texMgr(rctx.pDDevice->GetDevice().Get(), rctx.pDDevice->GetContext().Get());

    for (unsigned int i = 0; i < scene->mNumMaterials; i++) {
        aiMaterial* aiMat = scene->mMaterials[i];
        Material mat{};

        // デフォルト値を設定
        mat.diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
        mat.ambient = XMFLOAT4(0.2f, 0.2f, 0.2f, 1.0f);
        mat.specular = XMFLOAT4(0.5f, 0.5f, 0.5f, 1.0f);

        aiColor4D diffuse, ambient, specular;
        if (AI_SUCCESS == aiGetMaterialColor(aiMat, AI_MATKEY_COLOR_DIFFUSE, &diffuse)) {
            mat.diffuse = XMFLOAT4(diffuse.r, diffuse.g, diffuse.b, diffuse.a);
        }
        if (AI_SUCCESS == aiGetMaterialColor(aiMat, AI_MATKEY_COLOR_AMBIENT, &ambient))
            mat.ambient = XMFLOAT4(ambient.r, ambient.g, ambient.b, ambient.a);
        if (AI_SUCCESS == aiGetMaterialColor(aiMat, AI_MATKEY_COLOR_SPECULAR, &specular))
            mat.specular = XMFLOAT4(specular.r, specular.g, specular.b, specular.a);

        // テクスチャ読み込み
        mat.texture = nullptr;
        aiString texPath;
        if (aiMat->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
            std::string texFile = texPath.C_Str();

            // 相対パスの処理を改善
            std::filesystem::path baseDir = std::filesystem::path(file).parent_path();
            std::filesystem::path fullPath;

            // パスの正規化
            if (std::filesystem::path(texFile).is_absolute()) {
                fullPath = texFile;
            }
            else {
                fullPath = baseDir / texFile;
            }

            DBG_INFO("Attempting to load texture: " + fullPath.string());

            auto texture = texMgr.Load(fullPath.string());
            if (texture) {
                mat.texture = texture;
                DBG_INFO("Successfully loaded texture for material " + std::to_string(i) + ": " + fullPath.string());
            }
            else {
                DBG_ERROR("Failed to load texture for material " + std::to_string(i) + ": " + fullPath.string());

                // 代替テクスチャパスを試す
                std::vector<std::string> altPaths = {
                    (baseDir / "textures" / texFile).string(),
                    (baseDir / "Textures" / texFile).string(),
                    (baseDir / "texture" / texFile).string(),
                    (baseDir / "Texture" / texFile).string()
                };

                for (const auto& altPath : altPaths) {
                    if (std::filesystem::exists(altPath)) {
                        texture = texMgr.Load(altPath);
                        if (texture) {
                            mat.texture = texture;
                            DBG_INFO("Loaded alternative texture: " + altPath);
                            break;
                        }
                    }
                }
            }
        }
        else {
            DBG_INFO("Material " + std::to_string(i) + " has no diffuse texture");
        }

        m_materials.push_back(mat);
    }

    DBG_INFO("Loaded " + std::to_string(m_materials.size()) + " materials");
}

void ModelData::LoadMeshesFromNodes(const aiScene* scene, const aiNode* node,
    const Matrix& parentTransform, GameObjectSystem::RenderContext& rctx,
    float scaleBase) {
    if (!node) return;

    // ノードの変換行列を取得
    aiMatrix4x4 aiNodeTransform = node->mTransformation;

    // aiMatrix4x4 を DirectX::SimpleMath::Matrix に変換
    Matrix nodeTransform(
        aiNodeTransform.a1, aiNodeTransform.b1, aiNodeTransform.c1, aiNodeTransform.d1,
        aiNodeTransform.a2, aiNodeTransform.b2, aiNodeTransform.c2, aiNodeTransform.d2,
        aiNodeTransform.a3, aiNodeTransform.b3, aiNodeTransform.c3, aiNodeTransform.d3,
        aiNodeTransform.a4, aiNodeTransform.b4, aiNodeTransform.c4, aiNodeTransform.d4
    );

    // 累積変換行列を計算
    Matrix worldTransform = nodeTransform * parentTransform;


    // ノードに含まれるメッシュを処理
    for (unsigned int i = 0; i < node->mNumMeshes; i++) {
        unsigned int meshIndex = node->mMeshes[i];
        if (meshIndex >= scene->mNumMeshes) {
            DBG_ERROR("Invalid mesh index: " + std::to_string(meshIndex));
            continue;
        }

        aiMesh* aiMesh = scene->mMeshes[meshIndex];

        // メッシュデータを作成
        Mesh mesh = CreateMeshFromAiMesh(aiMesh, worldTransform, rctx, scaleBase);
        if (mesh.mesh) {
            m_meshes.push_back(mesh);        }
        else {
            DBG_ERROR("Failed to create mesh");
        }
    }

    // 子ノードを再帰処理
    for (unsigned int i = 0; i < node->mNumChildren; i++) {
        LoadMeshesFromNodes(scene, node->mChildren[i], worldTransform, rctx, scaleBase);
    }
}

ModelData::Mesh ModelData::CreateMeshFromAiMesh(const aiMesh* aiMesh, const Matrix& transform,
    GameObjectSystem::RenderContext& rctx, float scaleBase) {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    // 頂点データを読み込み
    vertices.reserve(aiMesh->mNumVertices);
    for (unsigned int v = 0; v < aiMesh->mNumVertices; v++) {
        Vertex vert{};

        // 位置座標（スケールを適用）
        Vector3 pos(aiMesh->mVertices[v].x * scaleBase,
            aiMesh->mVertices[v].y * scaleBase,
            aiMesh->mVertices[v].z * scaleBase);

        // ローカル変換行列を適用
        pos = Vector3::Transform(pos, transform);
        vert.pos = XMFLOAT3(pos.x, pos.y, pos.z);

        // 法線ベクトル（変換行列の回転部分を適用）
        if (aiMesh->HasNormals()) {
            Vector3 normal(aiMesh->mNormals[v].x, aiMesh->mNormals[v].y, aiMesh->mNormals[v].z);
            // 法線は位置と異なり、逆転置行列で変換すべきだが、
            // 今回は単純化してそのまま回転部分を適用
            Matrix rotationMatrix = transform;
            rotationMatrix.Translation(Vector3::Zero);
            normal = Vector3::TransformNormal(normal, rotationMatrix);
            normal.Normalize();
            vert.normal = XMFLOAT3(normal.x, normal.y, normal.z);
        }
        else {
            vert.normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
        }

        // UV座標（変換は不要）
        if (aiMesh->HasTextureCoords(0)) {
            vert.uv = XMFLOAT2(aiMesh->mTextureCoords[0][v].x,
                aiMesh->mTextureCoords[0][v].y);
        }
        else {
            vert.uv = XMFLOAT2(0.0f, 0.0f);
        }

        vertices.push_back(vert);
    }

    // インデックスデータを読み込み
    for (unsigned int f = 0; f < aiMesh->mNumFaces; f++) {
        const aiFace& face = aiMesh->mFaces[f];
        for (unsigned int j = 0; j < face.mNumIndices; j++) {
            indices.push_back(face.mIndices[j]);
        }
    }

    // MeshBuffer 作成
    Resource::MeshBuffer::Description desc{};
    desc.pVtx = vertices.data();
    desc.vtxSize = sizeof(Vertex);
    desc.vtxCount = static_cast<UINT>(vertices.size());
    desc.isWrite = false;

    desc.pIdx = indices.data();
    desc.idxSize = sizeof(unsigned int);
    desc.idxCount = static_cast<UINT>(indices.size());
    desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;

    auto buffer = std::make_shared<Resource::MeshBuffer>(desc, rctx);

    Mesh mesh{};
    mesh.mesh = buffer;
    mesh.materialID = aiMesh->mMaterialIndex;
    mesh.name = std::string(aiMesh->mName.C_Str());

    return mesh;
}

unsigned int ModelData::CountNodes(const aiNode* node) const {
    if (!node) return 0;

    unsigned int count = 1;
    for (unsigned int i = 0; i < node->mNumChildren; i++) {
        count += CountNodes(node->mChildren[i]);
    }
    return count;
}

void ModelData::CreateBone(const aiNode* node) {
    if (!node) return;
    // TODO: 再帰的にノードを走査して BONE を構築
    for (unsigned int i = 0; i < node->mNumChildren; i++) {
        CreateBone(node->mChildren[i]);
    }
}

void ModelData::RemakeVertex(int vtxSize, const std::function<void(RemakeInfo& data)>& func) {
    RemakeInfo info{};
    // TODO: 実際のバッファデータを info に入れて func を呼ぶ
    func(info);
}

void ModelData::LoadAnimation(const char* FileName, const char* Name, bool flip) {
    int flag = 0;
    if (flip) flag |= aiProcess_ConvertToLeftHanded;
    m_Animation[Name] = aiImportFile(FileName, flag);
    assert(m_Animation[Name]);
}
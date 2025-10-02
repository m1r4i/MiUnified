#pragma once
#include <vector>
#include <memory>
#include <functional>
#include <string>
#include <map>
#include <filesystem>
#include <SimpleMath.h>
#include <DirectXMath.h>

// Forward declarations
struct aiScene;
struct aiNode;
struct aiMesh;
namespace GameObjectSystem {
    struct RenderContext;
    namespace Resource {
        class MeshBuffer;
    }
    namespace DataSet {
        class Texture;
    }
}

namespace GameObjectSystem::DataSet {
    class ModelData {
    public:
        // 頂点構造体
        struct Vertex {
            DirectX::XMFLOAT3 pos;
            DirectX::XMFLOAT3 normal;
            DirectX::XMFLOAT2 uv;
        };

        // マテリアル構造体
        struct Material {
            DirectX::XMFLOAT4 diffuse;
            DirectX::XMFLOAT4 ambient;
            DirectX::XMFLOAT4 specular;
            std::shared_ptr<Texture> texture;
        };

        // メッシュ構造体
        struct Mesh {
            std::shared_ptr<Resource::MeshBuffer> mesh;
            unsigned int materialID;
            std::string name; // デバッグ用
        };

        // リメイク用情報構造体
        struct RemakeInfo {
            void* pVtx;
            int vtxSize;
            int vtxCount;
            void* pIdx;
            int idxSize;
            int idxCount;
        };

    public:
        ModelData();
        ~ModelData();

        bool Load(const char* file, GameObjectSystem::RenderContext& rctx,
            float scaleBase = 1.0f, bool flip = false, bool simple = false);

        const std::vector<Mesh>& GetMeshes() const { return m_meshes; }
        const std::vector<Material>& GetMaterials() const { return m_materials; }

        void CreateBone(const aiNode* node);
        void RemakeVertex(int vtxSize, const std::function<void(RemakeInfo& data)>& func);
        void LoadAnimation(const char* FileName, const char* Name, bool flip);

    private:
        // 新しいヘルパーメソッド
        void LoadMaterials(const aiScene* scene, const char* file, GameObjectSystem::RenderContext& rctx);
        void LoadMeshesFromNodes(const aiScene* scene, const aiNode* node,
            const DirectX::SimpleMath::Matrix& parentTransform,
            GameObjectSystem::RenderContext& rctx, float scaleBase);
        Mesh CreateMeshFromAiMesh(const aiMesh* aiMesh, const DirectX::SimpleMath::Matrix& transform,
            GameObjectSystem::RenderContext& rctx, float scaleBase);
        unsigned int CountNodes(const aiNode* node) const;

    private:
        std::vector<Mesh> m_meshes;
        std::vector<Material> m_materials;
        char* filepath;
        std::map<std::string, const struct aiScene*> m_Animation;
    };
}
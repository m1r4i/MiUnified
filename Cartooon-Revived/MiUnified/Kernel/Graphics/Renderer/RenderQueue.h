#pragma once
#include <vector>
#include <algorithm>
#include <functional>
#include <DirectXMath.h>
#include <SimpleMath.h>
#include "../../../GameObject/DataSet/Model/ModelData.h"

#include "RenderContext.h"

namespace GameObjectSystem {
    class RenderQueue {
    public:
        struct RenderCommand {
            std::shared_ptr<GameObjectSystem::Resource::MeshBuffer> meshBuffer;
            const GameObjectSystem::DataSet::ModelData::Material* material; // Å©ílï€éùÇµÇ»Ç¢
            DirectX::SimpleMath::Matrix worldMatrix;
            bool transparent = false;

            std::function<void(const RenderCommand&, RenderContext&)> drawFunc;
        };

        void AddMesh(const DataSet::ModelData::Mesh& mesh,
            const DataSet::ModelData::Material& material,  
            const DirectX::SimpleMath::Matrix& world,
            bool transparent,
            std::function<void(const RenderCommand&, RenderContext&)> func)
        {
            RenderCommand cmd{};
            cmd.meshBuffer = mesh.mesh;
            cmd.material = &material;          
            cmd.worldMatrix = world;
            cmd.transparent = transparent;
            cmd.drawFunc = std::move(func);
            m_commands.push_back(std::move(cmd));
        }


        void Clear() { m_commands.clear(); }

        void Sort() {
            // ìßñæï®ëÃÇå„ÇÎÇ…ëóÇÈó·
            std::sort(m_commands.begin(), m_commands.end(),
                [](const RenderCommand& a, const RenderCommand& b) {
                    return a.transparent < b.transparent;
                });
        }

        void DrawAll(RenderContext& rc) {
            for (auto& cmd : m_commands) {
                if (cmd.drawFunc) {
                    cmd.drawFunc(cmd, rc);
                }
            }
        }

        const std::vector<RenderCommand>& GetCommands() const { return m_commands; }

    private:
        std::vector<RenderCommand> m_commands;
    };
}

#pragma once
#include "../../../../MiUnified/Logger/DebugLog.h"

#include "../../../../MiUnified/GameObject/Components/Renderer/Renderer.h"
#include "../../../../MiUnified/Kernel/Graphics/Renderer/RenderQueue.h"
#include "../../../../MiUnified/GameObject/GameObject.h"
#include "../../../../MiUnified/GameObject/Resource/MeshBuffer.h"
#include "../../../../MiUnified/GameObject/Components/Transform/Transform.h"

#include <DirectXMath.h>
#include <SimpleMath.h>

namespace GameObjectSystem::Renderer {

    class SpriteRenderer : public Renderer {
    public:
        void SetPositionPx(float x, float y) { m_posPx = { x, y }; }
        void SetSizePx(float w, float h) { m_sizePx = { w, h }; }
        void SetTexture(ID3D11ShaderResourceView* srv) { m_texture = srv; }

		DirectX::SimpleMath::Vector2 GetPositionPx() const { return m_posPx; }
		DirectX::SimpleMath::Vector2 GetSizePx() const { return m_sizePx; }

        void Submit(RenderQueue& queue, RenderContext& ctx) override;

    private:
        DirectX::SimpleMath::Vector2 m_posPx{ 0,0 };   // ピクセル座標
        DirectX::SimpleMath::Vector2 m_sizePx{ 100,100 }; // ピクセル単位
        ID3D11ShaderResourceView* m_texture = nullptr;

		static std::shared_ptr<GameObjectSystem::Resource::MeshBuffer> quad; // 共有クアッドメッシュ
    };


} // namespace GameObjectSystem::Renderer

#pragma once
#include "../../../MiUnified/Logger/DebugLog.h"
#define _WINSOCKAPI_

#include "../../../MiUnified/Kernel/Graphics/DDevice.h"
#include "../../../MiUnified/Kernel/Graphics/Renderer/RenderContext.h"

namespace GameObjectSystem::Resource {
    class MeshBuffer {
    public:
        struct Description {
            const void* pVtx;
            UINT vtxSize;
            UINT vtxCount;
            bool isWrite;
            const void* pIdx;
            UINT idxSize;
            UINT idxCount;
            D3D11_PRIMITIVE_TOPOLOGY topology;
        };

    public:
        MeshBuffer(const Description& desc, RenderContext& rc);
        ~MeshBuffer();

        void Draw(RenderContext& rc, int count = 0);
        HRESULT Write(RenderContext& rc, void* pVtx);

        Description GetDesc();
        ID3D11Buffer* GetVertexBuffer();
        ID3D11Buffer* GetIndexBuffer();

    private:
        HRESULT CreateVertexBuffer(RenderContext& rc, const void* pVtx, UINT size, UINT count, bool isWrite);
        HRESULT CreateIndexBuffer(RenderContext& rc, const void* pIdx, UINT size, UINT count);

    private:
        ID3D11Buffer* m_pVtxBuffer;
        ID3D11Buffer* m_pIdxBuffer;
        Description m_desc;
    };
}

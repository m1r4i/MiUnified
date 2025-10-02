#include "MeshBuffer.h"

using namespace GameObjectSystem::Resource;

#define SAFE_RELEASE(p) do{if(p){p->Release(); p = nullptr;}}while(0)


MeshBuffer::MeshBuffer(const Description& desc, RenderContext& rc)
    : m_pVtxBuffer(nullptr), m_pIdxBuffer(nullptr), m_desc{}
{
    HRESULT hr = E_FAIL;
    hr = CreateVertexBuffer(rc, desc.pVtx, desc.vtxSize, desc.vtxCount, desc.isWrite);
    if (desc.pIdx) {
        hr = CreateIndexBuffer(rc, desc.pIdx, desc.idxSize, desc.idxCount);
    }
    m_desc = desc;

    // コピーして保持（再構築などで使う用）
    rsize_t vtxMemSize = desc.vtxSize * desc.vtxCount;
    void* pVtx = new char[vtxMemSize];
    memcpy_s(pVtx, vtxMemSize, desc.pVtx, vtxMemSize);
    m_desc.pVtx = pVtx;

    rsize_t idxMemSize = desc.idxSize * desc.idxCount;
    void* pIdx = new char[idxMemSize];
    memcpy_s(pIdx, idxMemSize, desc.pIdx, idxMemSize);
    m_desc.pIdx = pIdx;
}

MeshBuffer::~MeshBuffer() {
    delete[] m_desc.pIdx;
    delete[] m_desc.pVtx;
    SAFE_RELEASE(m_pIdxBuffer);
    SAFE_RELEASE(m_pVtxBuffer);
}

HRESULT MeshBuffer::CreateVertexBuffer(RenderContext& rc, const void* pVtx, UINT size, UINT count, bool isWrite) {
    D3D11_BUFFER_DESC bufDesc = {};
    bufDesc.ByteWidth = size * count;
    bufDesc.Usage = D3D11_USAGE_DEFAULT;
    bufDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    if (isWrite) {
        bufDesc.Usage = D3D11_USAGE_DYNAMIC;
        bufDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    }

    D3D11_SUBRESOURCE_DATA subResource = {};
    subResource.pSysMem = pVtx;

    return rc.pDDevice->GetDevice().Get()->CreateBuffer(&bufDesc, &subResource, &m_pVtxBuffer);
}

HRESULT MeshBuffer::CreateIndexBuffer(RenderContext& rc, const void* pIdx, UINT size, UINT count) {
    if (size != 2 && size != 4) return E_FAIL;

    D3D11_BUFFER_DESC bufDesc = {};
    bufDesc.ByteWidth = size * count;
    bufDesc.Usage = D3D11_USAGE_DEFAULT;
    bufDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA subResource = {};
    subResource.pSysMem = pIdx;

    return rc.pDDevice->GetDevice().Get()->CreateBuffer(&bufDesc, &subResource, &m_pIdxBuffer);
}

void MeshBuffer::Draw(RenderContext& rc, int count) {
    UINT stride = m_desc.vtxSize;
    UINT offset = 0;

    // トポロジ設定
    ID3D11HullShader* hullShader;
    rc.pDDevice->GetContext().Get()->HSGetShader(&hullShader, nullptr, nullptr);
    if (hullShader)
        hullShader->Release();
    else
        rc.pDDevice->GetContext().Get()->IASetPrimitiveTopology(m_desc.topology);

    // VB 設定
    rc.pDDevice->GetContext().Get()->IASetVertexBuffers(0, 1, &m_pVtxBuffer, &stride, &offset);

    // IB 設定 & 描画
    if (m_desc.idxCount > 0) {
        DXGI_FORMAT format = (m_desc.idxSize == 4) ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT;
        rc.pDDevice->GetContext().Get()->IASetIndexBuffer(m_pIdxBuffer, format, 0);
        rc.pDDevice->GetContext().Get()->DrawIndexed(count ? count : m_desc.idxCount, 0, 0);
    }
    else {
        rc.pDDevice->GetContext().Get()->Draw(count ? count : m_desc.vtxCount, 0);
    }
}

HRESULT MeshBuffer::Write(RenderContext& rc, void* pVtx) {
    if (!m_desc.isWrite) return E_FAIL;

    D3D11_MAPPED_SUBRESOURCE mapResource;
    HRESULT hr = rc.pDDevice->GetContext().Get()->Map(m_pVtxBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapResource);
    if (SUCCEEDED(hr)) {
        rsize_t size = m_desc.vtxCount * m_desc.vtxSize;
        memcpy_s(mapResource.pData, size, pVtx, size);
        rc.pDDevice->GetContext().Get()->Unmap(m_pVtxBuffer, 0);
    }
    return hr;
}

ID3D11Buffer* MeshBuffer::GetVertexBuffer() { return m_pVtxBuffer; }
ID3D11Buffer* MeshBuffer::GetIndexBuffer() { return m_pIdxBuffer; }
MeshBuffer::Description MeshBuffer::GetDesc() { return m_desc; }

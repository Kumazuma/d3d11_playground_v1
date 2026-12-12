#include "framework.h"
#include "MeshService.h"
#include "D3D11Service.h"

MeshService::MeshService(D3D11Service* pD3D11)
    : m_pD3D11(pD3D11)
{

}

MeshService::~MeshService()
{
    for (const auto& pair : m_staticMeshTable)
    {
        if (pair.second.pVertexBuffer != nullptr)
        {
            pair.second.pVertexBuffer->Release();
        }

        if (pair.second.pIndexBuffer != nullptr)
        {
            pair.second.pIndexBuffer->Release();
        }
    }
}

bool MeshService::RegisterStaticMesh(const GUID& meshId, const std::vector<StaticMesh>& vertices,
                                     const std::vector<UINT>& indices)
{
    HRESULT hr;
    auto itRet = m_staticMeshTable.emplace(meshId, StaticMeshData{});
    if (!itRet.second)
    {
        return false;
    }
    
    auto& data = itRet.first->second;
    auto device = m_pD3D11->GetDevice();
    CD3D11_BUFFER_DESC vertex{ static_cast<UINT>(sizeof(StaticMesh) * vertices.size()), D3D11_BIND_VERTEX_BUFFER };
    D3D11_SUBRESOURCE_DATA vertexData{ vertices.data(), vertex.ByteWidth, 0 };
    
    hr = device->CreateBuffer(&vertex, &vertexData, &data.pVertexBuffer);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        return false;
    }

    CD3D11_BUFFER_DESC index{ static_cast<UINT>(sizeof(UINT) * indices.size()), D3D11_BIND_INDEX_BUFFER };
    D3D11_SUBRESOURCE_DATA indexData{ indices.data(), index.ByteWidth, 0 };
    hr = device->CreateBuffer(&index, &indexData, &data.pIndexBuffer);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        return false;
    }

    data.indexCount = static_cast<UINT>(indices.size());
    data.vertexCount = static_cast<UINT>(vertices.size());
    return true;
}

const StaticMeshData* MeshService::GetStaticMesh(const GUID& meshId)
{
    auto it = m_staticMeshTable.find(meshId);
    if (it == m_staticMeshTable.end())
    {
        return nullptr;
    }

    return &it->second;
}

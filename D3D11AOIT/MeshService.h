#pragma once

#include <uuids.h>
#include <unordered_map>
#include <d3d11_4.h>
#include <DirectXMath.h>

class D3D11Service;
struct StaticMeshData
{
    ID3D11Buffer* pVertexBuffer;
    ID3D11Buffer* pIndexBuffer;
    UINT vertexCount;
    UINT indexCount;
};

struct StaticMesh
{
    DirectX::XMFLOAT3 position;
    DirectX::XMFLOAT3 normal;
    DirectX::XMFLOAT2 texcoord;
};

class MeshService
{
public:
    MeshService(D3D11Service* pD3D11);

    ~MeshService();

    bool RegisterStaticMesh(const GUID& meshId, const std::vector<StaticMesh>& vertices, const std::vector<UINT>& indices);

    const StaticMeshData* GetStaticMesh(const GUID& meshId);
    
private:
    D3D11Service* m_pD3D11;
    struct GuidHash
    {
        size_t operator()(const GUID& id) const noexcept
        {
            return std::hash<unsigned long>{}(id.Data1);
        }
    };

    std::unordered_map<GUID, StaticMeshData, GuidHash> m_staticMeshTable;
};

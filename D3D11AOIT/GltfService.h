#pragma once
#include <span>
#include <string>
#include <map>
#include <vector>
#include <DirectXMath.h>

struct DecodeMeshNode
{
    GUID id;
    GUID parentId;
    DirectX::XMFLOAT3 localPosition;
    DirectX::XMFLOAT3 localRotate;
    DirectX::XMFLOAT3 localScale;
    std::vector<DirectX::XMUINT3> indices;
    std::vector<DirectX::XMFLOAT3> vertices;
    std::vector<DirectX::XMFLOAT2> texcoords;
    std::vector<DirectX::XMFLOAT3> normals;
    std::vector<DirectX::XMUINT4> boneIndices;
    std::vector<DirectX::XMFLOAT4> boneWeights;
};

struct DecodedGltf
{
    std::map<GUID, std::wstring> nameTable;
    std::vector<DecodeMeshNode> meshTable;
};

struct IGltfVfs
{
public:
    virtual ~IGltfVfs() = default;
    virtual bool ExistsFile(std::wstring_view path);
    virtual bool ExistsDir(std::wstring_view path);
    virtual std::unique_ptr<std::istream> GetStream() = 0;
};

class GltfService
{
public:
    explicit GltfService(std::shared_ptr<IGltfVfs>&& vfs);
    explicit GltfService(const std::shared_ptr<IGltfVfs>& vfs) : GltfService{ std::shared_ptr{vfs} } {}
    HRESULT LoadGlb(std::wstring_view path, DecodedGltf* pOut);

private:
    std::shared_ptr<IGltfVfs> m_fileSystemShared;
};

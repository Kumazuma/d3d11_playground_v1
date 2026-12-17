#pragma once
#include <span>
#include <string>
#include <map>
#include <vector>
#include <DirectXMath.h>
#include <expected>
#include <variant>

struct DecodedMeshNode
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

struct Gltf
{
    struct Node
    {
        std::wstring_view id;
        std::wstring_view parentId;
        std::wstring_view meshId;
        std::wstring_view name;
        DirectX::XMFLOAT3 localPosition;
        DirectX::XMFLOAT3 localScale;
        DirectX::XMFLOAT4 localQuaternion;
    };

    struct Mesh
    {
        struct Sublet
        {
            std::wstring_view baseImageId;
            DirectX::XMFLOAT4 baseColor;
            std::vector<DirectX::XMUINT3> indices;
            std::vector<DirectX::XMFLOAT3> vertices;
            std::vector<DirectX::XMFLOAT2> texcoords;
            std::vector<DirectX::XMFLOAT3> normals;
            std::vector<DirectX::XMUINT4> boneIndices;
            std::vector<DirectX::XMFLOAT4> boneWeights;
        };

        std::wstring_view id;
        std::wstring_view name;
        std::vector<Sublet> sublets;
    };

    struct EmbeddedImage
    {
        std::wstring_view mimeType;
        std::vector<uint8_t> binary;
    };

    Gltf() = default;
    Gltf(const Gltf&) = delete;
    Gltf(Gltf&&) noexcept = default;
    Gltf& operator= (const Gltf&) = delete;
    Gltf& operator= (Gltf&&) noexcept = default;

    std::set<std::wstring> stringSet;
    std::map<std::wstring_view, std::variant<EmbeddedImage, std::wstring_view>> images;
    std::map<std::wstring_view, Node> nodes;
    std::map<std::wstring_view, Mesh> meshs;
};

struct DecodedGltf
{
    std::map<GUID, std::wstring> nameTable;
    std::vector<DecodedMeshNode> meshTable;
};

namespace Microsoft::glTF
{
    class IStreamReader;
    struct Node;
    class GLTFResourceReader;
    class Document;
}

struct IGltfVfs
{
public:
    virtual ~IGltfVfs() = default;
    virtual bool ExistsFile(std::wstring_view path) = 0;
    virtual bool ExistsDir(std::wstring_view path) = 0;
    virtual std::shared_ptr<std::istream> GetStream(std::wstring_view path) = 0;
};

class GltfService
{
    using Node = Microsoft::glTF::Node;
    using Document = Microsoft::glTF::Document;
    using GLTFResourceReader = Microsoft::glTF::GLTFResourceReader;
public:
    explicit GltfService(std::shared_ptr<IGltfVfs> vfs);
    auto LoadGlb(std::wstring_view path) -> std::expected<Gltf, HRESULT>;

private:
    std::shared_ptr<IGltfVfs> m_fileSystemShared;
    std::shared_ptr<Microsoft::glTF::IStreamReader> m_streamReaderShared;
};

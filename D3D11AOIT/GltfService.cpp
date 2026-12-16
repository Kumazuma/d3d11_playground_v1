#include "framework.h"
#include "GltfService.h"

#include <flat_map>
#include <numeric>
#include <GLTFSDK/Deserialize.h>
#include <GLTFSDK/GLBResourceReader.h>
#include <GLTFSDK/GLTFResourceReader.h>
#include <GLTFSDK/MeshPrimitiveUtils.h>
#include <ranges>

using namespace Microsoft::glTF;

namespace
{
    // The glTF SDK is decoupled from all file I/O by the IStreamReader (and IStreamWriter)
    // interface(s) and the C++ stream-based I/O library. This allows the glTF SDK to be used in
    // sandboxed environments, such as WebAssembly modules and UWP apps, where any file I/O code
    // must be platform or use-case specific.
    class GltfStreamReader : public IStreamReader
    {
    public:
        explicit GltfStreamReader(std::shared_ptr<IGltfVfs> vfs) 
            : m_vfsShared(std::move(vfs))
        {

        }

        // Resolves the relative URIs of any external resources declared in the glTF manifest
        std::shared_ptr<std::istream> GetInputStream(const std::string& filename) const override
        {
            std::array<wchar_t, 1024> convertedPath;
            size_t len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, filename.data(), filename.size() + 1, convertedPath.data(), convertedPath.size());
            auto s = m_vfsShared->GetStream(std::wstring_view{ convertedPath.data() });
            // In order to construct a valid stream:
            // 1. The filename argument will be encoded as UTF-8 so use filesystem::u8path to
            //    correctly construct a path instance.
            // 2. Generate an absolute path by concatenating m_pathBase with the specified filename
            //    path. The filesystem::operator/ uses the platform's preferred directory separator
            //    if appropriate.
            // 3. Always open the file stream in binary mode. The glTF SDK will handle any text
            //    encoding issues for us.
            // 
            // Check if the stream has no errors and is ready for I/O operations
            if (!s || !(*s))
            {
                throw std::runtime_error("Unable to create a valid input stream for uri: " + filename);
            }

            return s;
        }

    private:
        std::shared_ptr<IGltfVfs> m_vfsShared;
    };

}


class GltfImporter
{
public:
    HRESULT Import(Document& doc, GLTFResourceReader& resReader);
    
    HRESULT ImportMesh(const Mesh& mesh, Document& doc, GLTFResourceReader& resReader);

    HRESULT ImportNode(const Node& node, Document& doc, GLTFResourceReader& resReader);

    HRESULT ImportMaterial(Gltf::Mesh::Sublet& sublet, const Material& material, Document& doc, GLTFResourceReader& resReader);
    
    Gltf& GetResult() { return m_imported; }
    
    std::wstring_view Register(std::wstring&& str)
    {
        auto it = m_imported.stringSet.find(str);
        if (it == m_imported.stringSet.end())
        {
            it = m_imported.stringSet.emplace(std::move(str)).first;
        }

        return std::wstring_view(*it);
    }

    std::wstring_view Register(const std::string& str)
    {
        auto itCvtTable = m_convertTable.find(str);
        if (itCvtTable != m_convertTable.end())
            return itCvtTable->second;

        std::wstring wideStr;
        size_t len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.data(), str.size(), nullptr, 0);
        wideStr.resize(len);
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.data(), str.size(), wideStr.data(), wideStr.size());
        auto wide = Register(std::move(wideStr));
        m_convertTable.emplace(str, wide);
        return wide;
    }

private:
    Gltf m_imported;
    std::map<std::string, std::wstring_view> m_convertTable;
};

HRESULT GltfImporter::Import(Document& doc, GLTFResourceReader& resReader)
{
    for (auto mesh : doc.meshes.Elements())
    {
        auto ret = ImportMesh(mesh, doc, resReader);
        if (ret == S_OK)
            continue;

        m_imported.~Gltf();
        new(&m_imported) Gltf{};
        return ret;
    }

    // Load Node
    for (auto node : doc.nodes.Elements())
    {
        auto ret = ImportNode(node, doc, resReader);
        if (ret == S_OK)
            continue;

        m_imported.~Gltf();
        new(&m_imported) Gltf{};
        return ret;
    }

    // Set Parent
    for (auto node : doc.nodes.Elements())
    {
        auto id = Register(node.id);
        for (auto& childId : node.children)
        {
            auto wideChildId = Register(childId);
            auto itChildNode = m_imported.nodes.find(wideChildId);
            if (itChildNode == m_imported.nodes.end())
            {
                m_imported.~Gltf();
                new(&m_imported) Gltf{};
                return E_FAIL;
            }

            itChildNode->second.parentId = id;
        }
    }

    return S_OK;
}

HRESULT GltfImporter::ImportMesh(const Mesh& mesh, Document& doc, GLTFResourceReader& resReader)
{
    auto id = Register(mesh.id);
    auto name = Register(mesh.name);
    Gltf::Mesh convertedMesh;
    convertedMesh.name = name;
    for (auto& primitive : mesh.primitives)
    {
        if (primitive.mode != MESH_TRIANGLES)
        {
            return E_FAIL;
        }

        auto& sublet = convertedMesh.sublets.emplace_back(Gltf::Mesh::Sublet{});
        std::vector<float> positions;
        std::vector<float> texcoords;
        std::vector<float> normals;
        std::vector<uint32_t> indices;
        positions = MeshPrimitiveUtils::GetPositions(doc, resReader, primitive);
        if (!primitive.indicesAccessorId.empty())
        {
            indices = MeshPrimitiveUtils::GetIndices32(doc, resReader,
               doc.accessors.Get(primitive.indicesAccessorId));
        }
        else
        {
            indices.resize(positions.size() / 3);
            std::iota(indices.begin(), indices.end(), 0);
        }

        std::string accessorId;
        if (primitive.TryGetAttributeAccessorId("TEXCOORD_0", accessorId))
        { 
            texcoords = MeshPrimitiveUtils::GetTexCoords(doc, resReader,
                doc.accessors.Get(accessorId));
        }

        if (primitive.TryGetAttributeAccessorId("NORMAL", accessorId))
        {
            normals = MeshPrimitiveUtils::GetNormals(doc, resReader,
                doc.accessors.Get(accessorId));
        }

        if (positions.size() % 3 != 0)
            return E_FAIL;

        sublet.vertices.reserve(sublet.vertices.size() + positions.size() / 3);

        if (!primitive.materialId.empty())
        {
            auto material = doc.materials.Get(primitive.materialId);
            auto ret = ImportMaterial(sublet, material, doc, resReader);
            if (ret != S_OK)
                return E_FAIL;
        }

        using namespace DirectX;
        int iterator = 0;
        static constexpr float XMFLOAT3::* F32_3_FIELDS[]
        {
            &XMFLOAT3::x,
            &XMFLOAT3::y,
            &XMFLOAT3::z
        };

        static constexpr float XMFLOAT2::* F32_2_FIELDS[]
        {
            &XMFLOAT2::x,
            &XMFLOAT2::y
        };

        static constexpr UINT XMUINT3::* U32_3_FIELDS[]
        {
            &XMUINT3::x,
            &XMUINT3::y,
            &XMUINT3::z
        };

        for (auto value : positions)
        {
            const int index = iterator % 3;
            if (index == 0)
            {
                sublet.vertices.emplace_back(XMFLOAT3{});
            }

            sublet.vertices.back().*F32_3_FIELDS[index] = value;
            iterator += 1;
        }

        iterator = 0;
        for (auto value : normals)
        {
            const int index = iterator % 3;
            if (index == 0)
            {
                sublet.normals.emplace_back(XMFLOAT3{});
            }

            sublet.normals.back().*F32_3_FIELDS[index] = value;
            iterator += 1;
        }

        iterator = 0;
        for (auto value : texcoords)
        {
            const int index = iterator % 2;
            if (index == 0)
            {
                sublet.texcoords.emplace_back(XMFLOAT2{});
            }

            sublet.texcoords.back().*F32_2_FIELDS[index] = value;
            iterator += 1;
        }

        iterator = 0;
        for (auto value : indices)
        {
            const int index = iterator % 3;
            if (index == 0)
            {
                sublet.indices.emplace_back(XMUINT3{});
            }

            sublet.indices.back().*U32_3_FIELDS[index] = value;
            iterator += 1;
        }

        for (auto& position : sublet.vertices)
        {
            position.z *= -1.f;
        }

        for (auto& normal : sublet.normals)
        {
            normal.z *= -1.f;
        }

        for (auto& tri : sublet.indices)
        {
            std::swap(tri.x, tri.z);
        }

        
    }

    m_imported.meshs.emplace(id, std::move(convertedMesh));
    return S_OK;
}

DirectX::XMFLOAT3 Convert(const Vector3& v)
{
    return { v.x, v.y, v.z };
}

HRESULT GltfImporter::ImportNode(const Node& node, Document& doc, GLTFResourceReader& resReader)
{
    auto id = Register(node.id);
    auto name = Register(node.name);
    Gltf::Node cvtNode;
    cvtNode.id = id;
    cvtNode.name = name;
    cvtNode.meshId = Register(node.meshId);
    cvtNode.localPosition = Convert(node.translation);
    cvtNode.localScale = Convert(node.scale);
    cvtNode.localQuaternion = DirectX::XMFLOAT4{ node.rotation.x, node.rotation.y, node.rotation.z, node.rotation.w };
    m_imported.nodes.emplace(id, std::move(cvtNode));
    return S_OK;
}

HRESULT GltfImporter::ImportMaterial(Gltf::Mesh::Sublet& sublet, const Material& material, Document& doc,
    GLTFResourceReader& resReader)
{
    sublet.baseColor.x = material.metallicRoughness.baseColorFactor.r;
    sublet.baseColor.y = material.metallicRoughness.baseColorFactor.g;
    sublet.baseColor.z = material.metallicRoughness.baseColorFactor.b;
    sublet.baseColor.w = material.metallicRoughness.baseColorFactor.a;
    auto& textureId = material.metallicRoughness.baseColorTexture.textureId;
    if (textureId.empty())
    {
        return S_OK;
    }

    auto& texture = doc.textures.Get(textureId);
    auto& imageId = texture.imageId;
    if (imageId.empty())
    {
        return S_OK;
    }

    auto wideImageId = Register(imageId);
    sublet.baseImageId = wideImageId;
    if (m_imported.images.count(wideImageId) != 0)
    {
        return S_OK;
    }

    auto& image = doc.images.Get(imageId);
    if (!image.bufferViewId.empty())
    {
        auto mimeType = Register(image.mimeType);
        auto binary = resReader.ReadBinaryData(doc, image);
        Gltf::EmbeddedImage img{ mimeType, std::move(binary) };
        m_imported.images.emplace(wideImageId, std::move(img));
        return S_OK;
    }

    auto& url = image.uri;
    if (url.empty())
    {
        return E_FAIL;
    }

    if (url.starts_with("data:image/"))
    {
        return E_NOTIMPL;
    }

    auto wideUrl = Register(url);
    m_imported.images.emplace(wideImageId, wideUrl);
    return S_OK;
}

GltfService::GltfService(std::shared_ptr<IGltfVfs> vfs)
    : m_fileSystemShared{vfs}
    , m_streamReaderShared{std::make_shared<GltfStreamReader>(vfs)}
{

}

auto GltfService::LoadGlb(std::wstring_view path) ->std::expected<Gltf, HRESULT>
{
    auto file = m_fileSystemShared->GetStream(path);
    if (!file)
        return std::unexpected(E_INVALIDARG);

    auto glbResReader = std::make_unique<GLBResourceReader>(m_streamReaderShared, std::move(file));
    auto manifest = glbResReader->GetJson();

    Document document;
    try {
        document = Deserialize(manifest);
    }
    catch (const GLTFException& ex)
    {
        return std::unexpected(E_FAIL);
    }

    GltfImporter importer;
    auto ret = importer.Import(document, *glbResReader);
    if (ret == S_OK)
    {
        return std::move(importer.GetResult());
    }

    return std::unexpected(ret);
}

#include "framework.h"
#include "GltfService.h"
#include <GLTFSDK/Deserialize.h>
#include <GLTFSDK/GLBResourceReader.h>
#include <GLTFSDK/GLTFResourceReader.h>

using namespace Microsoft::glTF;

namespace
{
    // The glTF SDK is decoupled from all file I/O by the IStreamReader (and IStreamWriter)
    // interface(s) and the C++ stream-based I/O library. This allows the glTF SDK to be used in
    // sandboxed environments, such as WebAssembly modules and UWP apps, where any file I/O code
    // must be platform or use-case specific.
    class SpanStreamReader : public IStreamReader
    {
    public:
        SpanStreamReader(fs::path pathBase) : m_pathBase(std::move(pathBase))
        {
            assert(m_pathBase.has_root_path());
        }

        // Resolves the relative URIs of any external resources declared in the glTF manifest
        std::shared_ptr<std::istream> GetInputStream(const std::string& filename) const override
        {
            // In order to construct a valid stream:
            // 1. The filename argument will be encoded as UTF-8 so use filesystem::u8path to
            //    correctly construct a path instance.
            // 2. Generate an absolute path by concatenating m_pathBase with the specified filename
            //    path. The filesystem::operator/ uses the platform's preferred directory separator
            //    if appropriate.
            // 3. Always open the file stream in binary mode. The glTF SDK will handle any text
            //    encoding issues for us.
            auto streamPath = m_pathBase / fs::u8path(filename);
            auto stream = std::make_shared<std::ifstream>(streamPath, std::ios_base::binary);

            // Check if the stream has no errors and is ready for I/O operations
            if (!stream || !(*stream))
            {
                throw std::runtime_error("Unable to create a valid input stream for uri: " + filename);
            }

            return stream;
        }

    private:
        fs::path m_pathBase;
    };

}

GltfService::GltfService(std::shared_ptr<IGltfVfs>&& vfs)
    : m_fileSystemShared{std::move(vfs)}
{

}

HRESULT GltfService::LoadGlb(std::wstring_view path, DecodedGltf* pOut)
{
    auto glbReader = std::make_unique<GLBResourceReader>()
    std::unique_ptr<GLTFResourceReader> resourceReader;
    tinygltf3::Model model;
    tinygltf3::ErrorStack errStack;
    auto ret = tinygltf3::parse(model, errStack, content.data(), content.size());
    if (ret != TG3_OK)
        return E_FAIL;

    std::map<int, GUID> nodeIndexToGuidTable;

    for (auto& node : std::span{ model->nodes, model->nodes_count })
    {
        if (node.mesh != -1)
        {
            auto& mesh = model->meshes[node.mesh];
            for (const auto& p : std::span{mesh.primitives, mesh.primitives_count})
            {
                p.
            }
        }
    }

    return S_OK;
}

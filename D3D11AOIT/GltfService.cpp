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

GltfService::GltfService(std::shared_ptr<IGltfVfs> vfs)
    : m_fileSystemShared{vfs}
    , m_streamReaderShared{std::make_shared<GltfStreamReader>(vfs)}
{

}

HRESULT GltfService::LoadGlb(std::wstring_view path, DecodedGltf* pOut)
{
    auto file = m_fileSystemShared->GetStream(path);
    if (!file)
        return E_INVALIDARG;

    auto glbResReader = std::make_unique<GLBResourceReader>(m_streamReaderShared, std::move(file));
    auto manifest = glbResReader->GetJson();

    Document document;
    try {
        document = Deserialize(manifest);
    }
    catch (const GLTFException& ex)
    {
        return E_FAIL;
    }



    return S_OK;
}

#include "framework.h"
#include "GltfVfsFileDirectory.h"
#include <iostream>
#include <fstream>

GltfVfsFileDirectory::GltfVfsFileDirectory(std::wstring_view baseDir)
    : m_pathBase{baseDir}
{

}

bool GltfVfsFileDirectory::ExistsFile(std::wstring_view relPath)
{
    auto path = m_pathBase / relPath;
    return std::filesystem::is_regular_file(path);
}

bool GltfVfsFileDirectory::ExistsDir(std::wstring_view relPath)
{
    auto path = m_pathBase / relPath;
    return std::filesystem::is_directory(path);
}

std::shared_ptr<std::istream> GltfVfsFileDirectory::GetStream(std::wstring_view relPath)
{
    auto path = m_pathBase / relPath;
    auto stream = std::make_shared<std::ifstream>(path, std::ios_base::binary);
    if (!stream || !stream->is_open())
        stream.reset();

    return stream;
}

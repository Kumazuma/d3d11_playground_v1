#pragma once
#include "GltfService.h"
#include <filesystem>

class GltfVfsFileDirectory :
    public IGltfVfs
{
public:
    GltfVfsFileDirectory(std::wstring_view baseDir);

    bool ExistsFile(std::wstring_view relPath) override;
    
    bool ExistsDir(std::wstring_view relPath) override;

    std::shared_ptr<std::istream> GetStream(std::wstring_view relPath) override;

private:
    std::filesystem::path m_pathBase;
};

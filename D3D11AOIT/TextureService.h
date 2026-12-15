#pragma once
#include <d3d11_4.h>
#include <span>
#include <DirectXMath.h>
#include <wincodec.h>

class D3D11Service;

enum class TextureFormat
{
    Unknown,
    Png,
    Dds
};

enum class TextureUsage
{
    Unknown,
    BaseColor,
    Emissive,
    Normal,
    Roughness,
    Occlusion
};

class TextureService
{
    struct Texture
    {
        ID3D11Texture2D* pTex;
        ID3D11ShaderResourceView* pSrv;
    };
public:
    TextureService(D3D11Service* pD3D11);

    ~TextureService();

    bool Register2D(const GUID& id, TextureFormat format, TextureUsage usage, std::span<uint8_t> content);

    HRESULT GetTexture(const GUID& id, const GUID& itfUuid, void** ppOut);

private:
    bool LoadPng(Texture& texture, TextureUsage usage, std::span<uint8_t> content);

private:
    D3D11Service* m_pD3D11;
    IWICImagingFactory2* m_pWicFactory;
    struct GuidHash
    {
        size_t operator()(const GUID& id) const noexcept
        {
            return std::hash<unsigned long>{}(id.Data1);
        }
    };

    std::unordered_map<GUID, Texture, GuidHash> m_textureTable;
};

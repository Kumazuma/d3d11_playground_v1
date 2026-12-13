#include "framework.h"
#include "TextureService.h"
#include "D3D11Service.h"
#include <wrl.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <limits>
#include <new>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")

using namespace Microsoft::WRL;

class SpanStream final : public IStream
{
public:
    explicit SpanStream(std::span<const uint8_t> content)
        : m_content(content)
    {
    }

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return m_refCount.fetch_add(1, std::memory_order_relaxed) + 1;
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const auto refCount = m_refCount.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (refCount == 0)
            delete this;

        return refCount;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override
    {
        if (ppvObject == nullptr)
            return E_POINTER;

        *ppvObject = nullptr;
        if (riid == __uuidof(IUnknown))
            *ppvObject = static_cast<IUnknown*>(this);
        else if (riid == __uuidof(ISequentialStream))
            *ppvObject = static_cast<ISequentialStream*>(this);
        else if (riid == __uuidof(IStream))
            *ppvObject = static_cast<IStream*>(this);
        else
            return E_NOINTERFACE;

        AddRef();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Read(void* buffer, ULONG size, ULONG* bytesRead) override
    {
        if (bytesRead != nullptr)
            *bytesRead = 0;
        if (buffer == nullptr && size != 0)
            return STG_E_INVALIDPOINTER;

        const auto count = static_cast<ULONG>(std::min<ULONGLONG>(size, Available()));
        if (count != 0)
        {
            std::memcpy(buffer, m_content.data() + static_cast<size_t>(m_offset), count);
            m_offset += count;
        }

        if (bytesRead != nullptr)
            *bytesRead = count;

        return count == size ? S_OK : S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE Write(const void*, ULONG, ULONG* bytesWritten) override
    {
        if (bytesWritten != nullptr)
            *bytesWritten = 0;

        return STG_E_ACCESSDENIED;
    }

    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER* newPosition) override
    {
        ULONGLONG base = 0;
        switch (origin)
        {
        case STREAM_SEEK_SET:
            break;
        case STREAM_SEEK_CUR:
            base = m_offset;
            break;
        case STREAM_SEEK_END:
            base = m_content.size();
            break;
        default:
            return STG_E_INVALIDFUNCTION;
        }

        if (move.QuadPart < 0)
        {
            const auto distance = static_cast<ULONGLONG>(-(move.QuadPart + 1)) + 1;
            if (distance > base)
                return STG_E_SEEKERROR;

            m_offset = base - distance;
        }
        else
        {
            const auto distance = static_cast<ULONGLONG>(move.QuadPart);
            if (distance > std::numeric_limits<ULONGLONG>::max() - base)
                return STG_E_SEEKERROR;

            m_offset = base + distance;
        }

        if (newPosition != nullptr)
            newPosition->QuadPart = m_offset;

        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER) override
    {
        return STG_E_ACCESSDENIED;
    }

    HRESULT STDMETHODCALLTYPE CopyTo(IStream* destination, ULARGE_INTEGER size,
                                     ULARGE_INTEGER* bytesRead, ULARGE_INTEGER* bytesWritten) override
    {
        if (bytesRead != nullptr)
            bytesRead->QuadPart = 0;
        if (bytesWritten != nullptr)
            bytesWritten->QuadPart = 0;
        if (destination == nullptr)
            return STG_E_INVALIDPOINTER;

        const auto count = std::min(size.QuadPart, Available());
        ULONGLONG totalRead = 0;
        ULONGLONG totalWritten = 0;
        while (totalRead < count)
        {
            const auto chunk = static_cast<ULONG>(
                std::min<ULONGLONG>(count - totalRead, std::numeric_limits<ULONG>::max()));
            const auto* data = m_content.data() + static_cast<size_t>(m_offset);
            m_offset += chunk;
            totalRead += chunk;

            ULONG written = 0;
            const auto hr = destination->Write(data, chunk, &written);
            totalWritten += written;
            if (bytesRead != nullptr)
                bytesRead->QuadPart = totalRead;
            if (bytesWritten != nullptr)
                bytesWritten->QuadPart = totalWritten;

            if (FAILED(hr))
                return hr;
            if (written != chunk)
                return STG_E_MEDIUMFULL;
        }

        return count == size.QuadPart ? S_OK : S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE Commit(DWORD) override
    {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Revert() override
    {
        return STG_E_INVALIDFUNCTION;
    }

    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override
    {
        return STG_E_INVALIDFUNCTION;
    }

    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override
    {
        return STG_E_INVALIDFUNCTION;
    }

    HRESULT STDMETHODCALLTYPE Stat(STATSTG* stat, DWORD flags) override
    {
        if (stat == nullptr)
            return STG_E_INVALIDPOINTER;
        if (flags != STATFLAG_DEFAULT && flags != STATFLAG_NONAME && flags != STATFLAG_NOOPEN)
            return STG_E_INVALIDFLAG;

        *stat = {};
        stat->type = STGTY_STREAM;
        stat->cbSize.QuadPart = m_content.size();
        stat->grfMode = STGM_READ;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Clone(IStream** stream) override
    {
        if (stream == nullptr)
            return STG_E_INVALIDPOINTER;

        *stream = nullptr;
        auto clone = new(std::nothrow) SpanStream(m_content);
        if (clone == nullptr)
            return E_OUTOFMEMORY;

        clone->m_offset = m_offset;
        *stream = clone;
        return S_OK;
    }

private:
    ULONGLONG Available() const
    {
        return m_offset < m_content.size() ? m_content.size() - m_offset : 0;
    }

    std::atomic<ULONG> m_refCount{1};
    ULONGLONG m_offset = 0;
    // The caller owns the bytes and keeps them alive for this stream and its clones.
    std::span<const uint8_t> m_content;
};

TextureService::TextureService(D3D11Service* pD3D11)
    : m_pD3D11{pD3D11}
    , m_pWicFactory{}
{
    HRESULT hr;
    hr = CoCreateInstance(CLSID_WICImagingFactory2, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_pWicFactory));
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
        throw std::runtime_error("Failed to create WIC Component");

}

TextureService::~TextureService()
{
    for (auto& pair: m_textureTable)
    {
        pair.second.pSrv->Release();
        pair.second.pTex->Release();
    }
}

bool TextureService::Register2D(const GUID& id, TextureFormat format, TextureUsage usage, std::span<uint8_t> content)
{
    auto ret = m_textureTable.emplace(id, Texture{});
    if (!ret.second)
        return false;

    switch (format)
    {
    case TextureFormat::Unknown:
        return false;
    case TextureFormat::Dds:
        // Current Not Supported!
        return false;

    case TextureFormat::Png:
        if (!LoadPng(ret.first->second, usage, content))
        {
            m_textureTable.erase(ret.first);
            return false;
        }
    }

    return true;
}

HRESULT TextureService::GetTexture(const GUID& id, const GUID& itfUuid, void** ppOut)
{
    auto it = m_textureTable.find(id);
    if (it == m_textureTable.end())
        return E_INVALIDARG;

    IUnknown* pItf = nullptr;
    if (itfUuid == __uuidof(ID3D11Texture2D))
    {
        pItf = it->second.pTex;
    }
    else if (itfUuid == __uuidof(ID3D11ShaderResourceView))
    {
        pItf = it->second.pSrv;
    }
    else
    {
        return E_NOINTERFACE;
    }

    *ppOut = pItf;
    pItf->AddRef();
    return S_OK;
}

bool TextureService::LoadPng(Texture& texture, TextureUsage usage, std::span<uint8_t> content)
{
    if (content.empty())
        return false;

    ComPtr<IStream> stream;
    stream.Attach(new(std::nothrow) SpanStream(content));
    if (stream == nullptr)
        return false;

    ComPtr<IWICBitmapDecoder> decoder;
    auto hr = m_pWicFactory->CreateDecoder(GUID_ContainerFormatPng, nullptr, &decoder);
    if (FAILED(hr))
        return false;

    hr = decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand);
    if (FAILED(hr))
        return false;

    ComPtr<IWICBitmapFrameDecode> frame;
    hr = decoder->GetFrame(0, &frame);
    if (FAILED(hr))
        return false;

    UINT width = 0;
    UINT height = 0;
    hr = frame->GetSize(&width, &height);
    constexpr UINT maxDimension = D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;
    if (FAILED(hr) || width == 0 || height == 0 || width > maxDimension || height > maxDimension)
        return false;

    ComPtr<IWICFormatConverter> converter;
    hr = m_pWicFactory->CreateFormatConverter(&converter);
    if (FAILED(hr))
        return false;

    hr = converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                               WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr))
        return false;

    constexpr UINT bytesPerPixel = 4;
    const UINT rowPitch = width * bytesPerPixel;
    const UINT byteCount = rowPitch * height;
    std::vector<BYTE> pixels(byteCount);
    hr = converter->CopyPixels(nullptr, rowPitch, byteCount, pixels.data());
    if (FAILED(hr))
        return false;

    DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
    switch (usage)
    {
    case TextureUsage::BaseColor:
    case TextureUsage::Emissive:
        format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        break;
    default:
        break;
    }

    const CD3D11_TEXTURE2D_DESC desc{
        format, width, height, 1, 1,
        D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE
    };
    const D3D11_SUBRESOURCE_DATA initialData{pixels.data(), rowPitch, 0};

    auto device = m_pD3D11->GetDevice();
    ComPtr<ID3D11Texture2D> pngTexture;
    hr = device->CreateTexture2D(&desc, &initialData, &pngTexture);
    if (FAILED(hr))
        return false;

    ComPtr<ID3D11ShaderResourceView> srv;
    hr = device->CreateShaderResourceView(pngTexture.Get(), nullptr, &srv);
    if (FAILED(hr))
        return false;

    texture.pTex = pngTexture.Detach();
    texture.pSrv = srv.Detach();
    return true;
}

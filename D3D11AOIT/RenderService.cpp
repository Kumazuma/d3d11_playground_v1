#include "framework.h"
#include "RenderService.h"
#include <wrl.h>

using namespace Microsoft::WRL;

RenderService::RenderService(wxWindow* window)
    : m_pRtv(nullptr)
    , m_d3d11Service()
    , m_meshService(&m_d3d11Service)
{
    m_d3d11Service.BindWindow(window);

    ComPtr<ID3D11Texture2D> backBufferPtr;
    auto swapChain = m_d3d11Service.GetSwapChain();

    swapChain->GetBuffer(0, __uuidof(backBufferPtr), &backBufferPtr);

    auto device = m_d3d11Service.GetDevice();
    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc{};
    rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    device->CreateRenderTargetView(backBufferPtr.Get(), &rtvDesc, &m_pRtv);
}

RenderService::~RenderService()
{
    if (m_pRtv != nullptr)
    {
        m_pRtv->Release();
    }
}

void RenderService::ResizeTarget(const wxSize& size)
{
    ComPtr<ID3D11Texture2D> backBufferPtr;
    auto context = m_d3d11Service.GetContext();
    context->ClearState();
    m_pRtv->Release();
    m_pRtv = nullptr;
    auto swapChain = m_d3d11Service.GetSwapChain();

    HRESULT hr = swapChain->ResizeBuffers(0, size.GetWidth(), size.GetHeight(), DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr))
        throw std::runtime_error("Failed to resize swap chain buffers");


    swapChain->GetBuffer(0, __uuidof(backBufferPtr), &backBufferPtr);

    auto device = m_d3d11Service.GetDevice();
    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc{};
    rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    device->CreateRenderTargetView(backBufferPtr.Get(), &rtvDesc, &m_pRtv);
}

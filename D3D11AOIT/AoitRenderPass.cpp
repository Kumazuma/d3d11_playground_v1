#include "framework.h"
#include "AoitRenderPass.h"
#include "AoitPixelShaderBytecode.h"
#include "AoitResolvePixelShader.h"
#include "AoitSimpleVsBc.h"
#include <span>

AoitRenderPass::AoitRenderPass(RenderService* pRenderService)
    : m_pRenderService(pRenderService)
    , m_aoitTexPtrs{}
    , m_uavPtrAoit{}
    , m_srvPtrAoit{}
    , m_pDepthState{}
    , m_pBlendState{}
    , m_pPixelShader(nullptr)
{
    InitializePixelShader();
    InitializeBlendState();
    InitializeResolvePassVs();

    auto viewport = pRenderService->GetViewport();
    ResetAoitResource(viewport.x, viewport.y);

}

AoitRenderPass::~AoitRenderPass()
{
    SafeRelease(m_pResolveVertexShader);
    SafeRelease(m_pPixelShader);
    SafeRelease(m_pPsResolve);
    SafeRelease(m_pDepthState);
    SafeRelease(m_pBlendState);
    ReleaseAoitResource();
}

void AoitRenderPass::OnAfterChangedViewport()
{
    auto size = m_pRenderService->GetViewport();
    ResetAoitResource(size.x, size.y);
}

void AoitRenderPass::OnBeforeRender()
{
    auto& d3dService = m_pRenderService->GetD3DService();
    auto context = d3dService.GetContext();
    auto pDsv = m_pRenderService->GetDepthStencolView();
    context->OMSetDepthStencilState(m_pDepthState, 0);
    context->ClearUnorderedAccessViewUint(m_uavPtrAoit[ID_NODE_COUNT], std::array<UINT, 4>{0, 0, 0, 0}.data());
    context->PSSetShader(m_pPixelShader, nullptr, 0);

    auto uavs = std::span<ID3D11UnorderedAccessView*>(m_uavPtrAoit);
    context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, pDsv, 0, uavs.size(), uavs.data(), nullptr);


}

void AoitRenderPass::OnAfterRender()
{
    auto& d3dService = m_pRenderService->GetD3DService();
    auto context = d3dService.GetContext();
    auto pDsv = m_pRenderService->GetDepthStencolView();
    auto pRtv = m_pRenderService->GetRenderTargetView();
    context->OMSetBlendState(m_pBlendState, std::array<float, 4>{1.f, 1.f, 1.f, 1.f}.data(), 0xffffffff);
    context->VSSetShader(m_pResolveVertexShader, nullptr, 0);
    context->PSSetShader(m_pPsResolve, nullptr, 0);
    context->OMSetRenderTargetsAndUnorderedAccessViews(1, &pRtv, pDsv, 0, 0, nullptr, nullptr);
    context->PSSetShaderResources(0, m_srvPtrAoit.size(), m_srvPtrAoit.data());
    context->Draw(3, 0);
}

void AoitRenderPass::InitializePixelShader()
{
    HRESULT hr;
    auto& d3dService = m_pRenderService->GetD3DService();
    auto device = d3dService.GetDevice();
    hr = device->CreatePixelShader(AOIT_RESOLVE_PIXEL_SHADER_BC, sizeof(AOIT_RESOLVE_PIXEL_SHADER_BC), nullptr, &m_pPsResolve);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create pixel shader");
    }

    hr = device->CreatePixelShader(AOIT_PIXEL_SHADER_BYTECODE, sizeof(AOIT_PIXEL_SHADER_BYTECODE), nullptr, &m_pPixelShader);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create pixel shader");
    }
}

void AoitRenderPass::ResetAoitResource(UINT w, UINT h)
{
    bool needReset = false;
    for (auto it : m_aoitTexPtrs)
    {
        needReset = it == nullptr;
        if (needReset)
            break;

        D3D11_TEXTURE2D_DESC prevDepthTextureDesc{};
        it->GetDesc(&prevDepthTextureDesc);
        needReset = prevDepthTextureDesc.Width < w || prevDepthTextureDesc.Height < h;
    }

    if (!needReset)
    {
        // No reset needed
        return;
    }

    ReleaseAoitResource();

    auto& d3dService = m_pRenderService->GetD3DService();
    auto device = d3dService.GetDevice();
    HRESULT hr;
    CD3D11_TEXTURE2D_DESC depthDesc{ DXGI_FORMAT_R32G32B32A32_FLOAT, w, h };
    depthDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    hr = device->CreateTexture2D(&depthDesc, nullptr, &m_aoitTexPtrs[ID_DEPTH]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT depth texture");
    }

    CD3D11_TEXTURE2D_DESC colorDesc{ DXGI_FORMAT_R8G8B8A8_UNORM, w, h };
    colorDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    for (uint32_t i = ID_RED; i < ID_NODE_COUNT; ++i)
    {
        hr = device->CreateTexture2D(&colorDesc, nullptr, &m_aoitTexPtrs[i]);
        assert(SUCCEEDED(hr));
        if (FAILED(hr))
        {
            throw std::runtime_error("Failed to create AOIT color texture");
        }
    }

    CD3D11_TEXTURE2D_DESC nodeCountDesc{ DXGI_FORMAT_R8_UINT, w, h };
    nodeCountDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    hr = device->CreateTexture2D(&nodeCountDesc, nullptr, &m_aoitTexPtrs[ID_NODE_COUNT]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT node count texture");
    }

    CD3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc{ D3D11_UAV_DIMENSION_TEXTURE2D, DXGI_FORMAT_UNKNOWN };
    for (uint32_t i = ID_DEPTH; i < ID_MAX; ++i)
    {

        hr = device->CreateUnorderedAccessView(m_aoitTexPtrs[i], nullptr, &m_uavPtrAoit[i]);
        assert(SUCCEEDED(hr));
        if (FAILED(hr))
        {
            throw std::runtime_error("Failed to create AOIT unordered access view");
        }
    }

    for (uint32_t i = ID_DEPTH; i < ID_MAX; ++i)
    {
        hr = device->CreateShaderResourceView(m_aoitTexPtrs[i], nullptr, &m_srvPtrAoit[i]);
        assert(SUCCEEDED(hr));
        if (FAILED(hr))
        {
            throw std::runtime_error("Failed to create AOIT node count shader resource view");
        }
    }
}

void AoitRenderPass::ReleaseAoitResource()
{
    for (auto& it : m_aoitTexPtrs)
    {
        SafeRelease(it);
    }

    for (auto& it : m_uavPtrAoit)
    {
        SafeRelease(it);
    }

    for (auto& it : m_srvPtrAoit)
    {
        SafeRelease(it);
    }
}

void AoitRenderPass::InitializeBlendState()
{
    HRESULT hr;
    auto& d3dService = m_pRenderService->GetD3DService();
    auto device = d3dService.GetDevice();
    CD3D11_DEPTH_STENCIL_DESC depthStencilDesc(D3D11_DEFAULT);
    depthStencilDesc.DepthEnable = true;
    depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    depthStencilDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    hr = device->CreateDepthStencilState(&depthStencilDesc, &m_pDepthState);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create depth stencil state");
    }

    CD3D11_BLEND_DESC blendStateDesc{ D3D11_DEFAULT };
    blendStateDesc.RenderTarget[0].BlendEnable = true;
    blendStateDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    blendStateDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendStateDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendStateDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendStateDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blendStateDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;

    hr = device->CreateBlendState(&blendStateDesc, &m_pBlendState);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create blend state");
    }
}

void AoitRenderPass::InitializeResolvePassVs()
{
    HRESULT hr;
    auto& d3dService = m_pRenderService->GetD3DService();
    auto device = d3dService.GetDevice();
    hr = device->CreateVertexShader(AOIT_SIMPLE_VS_BC, sizeof(AOIT_SIMPLE_VS_BC), nullptr, &m_pResolveVertexShader);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create resolve vertex shader");
    }
}

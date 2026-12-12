#include "framework.h"
#include "D3D11Service.h"

#include <array>
#include <wrl.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")


using namespace Microsoft::WRL;

D3D11Service::D3D11Service()
    : m_pDevice(nullptr)
    , m_pContext(nullptr)
    , m_pDxgiFactory(nullptr)
    , m_pSwapChain(nullptr)
{
    HRESULT hr;
    ComPtr<ID3D11Device> devicePtr;
    ComPtr<ID3D11DeviceContext> contextPtr;
    ComPtr<IDXGIFactory2> dxgiFactoryPtr;
    auto featureLevels = std::to_array<D3D_FEATURE_LEVEL>({
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0
        });

    D3D_FEATURE_LEVEL actualFeatureLevel;
    hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_DEBUG, featureLevels.data(), featureLevels.size(), D3D11_SDK_VERSION, &devicePtr, &actualFeatureLevel, &contextPtr);
    if (FAILED(hr))
        throw std::runtime_error("Failed to create D3D11 device");

    hr = devicePtr->QueryInterface(IID_PPV_ARGS(&m_pDevice));
    if (FAILED(hr))
        throw std::runtime_error("Failed to query D3D11 device interface");
    hr = contextPtr->QueryInterface(IID_PPV_ARGS(&m_pContext));
    if (FAILED(hr))
        throw std::runtime_error("Failed to query D3D11 device context interface");

    hr = CreateDXGIFactory2(0, __uuidof(dxgiFactoryPtr), &dxgiFactoryPtr);
    if (FAILED(hr))
        throw std::runtime_error("Failed to create DXGI factory");

    hr = dxgiFactoryPtr->QueryInterface(IID_PPV_ARGS(&m_pDxgiFactory));
    if (FAILED(hr))
        throw std::runtime_error("Failed to query DXGI factory interface");

}

D3D11Service::~D3D11Service()
{
    if (m_pContext != nullptr)
        m_pContext->Release();

    if (m_pDevice != nullptr)
        m_pDevice->Release();

    if (m_pDxgiFactory != nullptr)
        m_pDxgiFactory->Release();

    if (m_pSwapChain != nullptr)
        m_pSwapChain->Release();
}

bool D3D11Service::BindWindow(wxWindow* window)
{
    if (m_pSwapChain != nullptr)
        return false;

    HRESULT hr;
    auto clientSize{ window->GetSize() };
    DXGI_SWAP_CHAIN_DESC1 swapChainDesc {
        .Width = static_cast<UINT>(clientSize.GetWidth()),
        .Height = static_cast<UINT>(clientSize.GetHeight()),
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc = {
            .Count = 1,
            .Quality = 0
        },
        .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
        .BufferCount = 2,
        .Scaling = DXGI_SCALING_NONE,
        .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
        .AlphaMode = DXGI_ALPHA_MODE_IGNORE
    };

    hr = m_pDxgiFactory->CreateSwapChainForHwnd(m_pDevice, window->GetHWND(), &swapChainDesc, nullptr, nullptr, &m_pSwapChain);
    if (FAILED(hr))
        throw std::runtime_error("Failed to create swap chain");

    return true;
}

HRESULT D3D11Service::GetDevice(ID3D11Device5** ppDevice)
{
    if (ppDevice == nullptr)
        return E_INVALIDARG;

    *ppDevice = m_pDevice;
    m_pDevice->AddRef();
    return S_OK;
}

HRESULT D3D11Service::GetContext(ID3D11DeviceContext4** ppContext)
{
    if (ppContext == nullptr)
        return E_INVALIDARG;

    *ppContext = m_pContext;
    m_pContext->AddRef();
    return S_OK;
}

HRESULT D3D11Service::GetSwapChain(IDXGISwapChain1** ppSwapChain)
{
    if (ppSwapChain == nullptr)
        return E_INVALIDARG;

    *ppSwapChain = m_pSwapChain;
    m_pSwapChain->AddRef();
    return S_OK;
}

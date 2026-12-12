#pragma once
#include <d3d11_4.h>
#include <dxgi1_5.h>
#include <wx/wx.h>

class D3D11Service
{
public:
    D3D11Service();

    D3D11Service(const D3D11Service&) = delete;

    ~D3D11Service();

    bool BindWindow(wxWindow* window);

    void Resize(UINT width, UINT height);

    HRESULT GetDevice(ID3D11Device5** ppDevice);

    HRESULT GetContext(ID3D11DeviceContext4** ppContext);

    HRESULT GetSwapChain(IDXGISwapChain1** ppSwapChain);

    ID3D11Device5* GetDevice() const { return m_pDevice; }

    ID3D11DeviceContext4* GetContext() const { return m_pContext; }

    IDXGISwapChain1* GetSwapChain() const { return m_pSwapChain; }

private:
    ID3D11Device5* m_pDevice;
    ID3D11DeviceContext4* m_pContext;
    IDXGIFactory2* m_pDxgiFactory;
    IDXGISwapChain1* m_pSwapChain;

};

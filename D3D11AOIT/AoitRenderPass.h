#pragma once
#include "RenderService.h"
class AoitRenderPass :
    public IRenderPass
{
    enum
    {
        ID_DEPTH = 0,
        ID_RED,
        ID_GREEN,
        ID_BLUE,
        ID_ALPHA,
        ID_NODE_COUNT,
        ID_MAX
    };
public:
    explicit AoitRenderPass(RenderService* pRenderService);

    ~AoitRenderPass() override;

    void OnBeforeChangedViewport() override {}

    void OnAfterChangedViewport() override;

    void OnBeforeRender() override;

    void OnAfterRender() override;

private:
    void InitializePixelShader();

    void ResetAoitResource(UINT w, UINT h);

    void ReleaseAoitResource();

    void InitializeBlendState();

    void InitializeResolvePassVs();

private:
    RenderService* m_pRenderService;
    ID3D11VertexShader* m_pResolveVertexShader;
    ID3D11PixelShader* m_pPixelShader;
    ID3D11PixelShader* m_pPsResolve;

    std::array<ID3D11Texture2D*, ID_MAX> m_aoitTexPtrs;
    std::array<ID3D11UnorderedAccessView*, ID_MAX> m_uavPtrAoit;
    std::array<ID3D11ShaderResourceView*, ID_MAX> m_srvPtrAoit;

    ID3D11DepthStencilState* m_pDepthState;
    ID3D11BlendState* m_pBlendState;
    
};


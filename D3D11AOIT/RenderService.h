#pragma once
#include "D3D11Service.h"
#include "MeshService.h"

class RenderService
{
public:
    explicit RenderService(wxWindow* window);

    RenderService(const RenderService&) = delete;

    RenderService(RenderService&&) = delete;

    virtual ~RenderService();

    virtual void Render() = 0;

    virtual void ResizeTarget(const wxSize& size);
protected:
    ID3D11RenderTargetView* m_pRtv;
    D3D11Service m_d3d11Service;
    MeshService m_meshService;
};

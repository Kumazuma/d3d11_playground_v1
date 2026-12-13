#pragma once
#include "D3D11Service.h"
#include "MeshService.h"
#include <optional>

enum class ObjectType
{
    Cube,
    Sphere,
    Cylinder
};

enum class RenderPassKind
{
    Deferred,
    TransparentForward,
    Custom
};

template<typename T>
static auto SafeRelease(T& ptr)
{
    if (ptr != nullptr)
    {
        ptr->Release();
        ptr = nullptr;
    }
}

struct IRenderPass
{
    virtual ~IRenderPass() = default;

    virtual void OnBeforeRender() = 0;

    virtual void OnAfterRender() = 0;

    virtual void OnBeforeChangedViewport() = 0;

    virtual void OnAfterChangedViewport() = 0;
};

class RenderService
{
protected:
    struct Object
    {
        GUID id;
        GUID mesh;
        GUID renderPass;
        size_t prevTick;
        size_t updateTick;
        DirectX::XMFLOAT3 color;
        DirectX::XMFLOAT3 position;
        DirectX::XMFLOAT3 rotate;
        DirectX::XMFLOAT3 scale;
        float opacity;
    };

    struct ObjectCBufferLayout
    {
        DirectX::XMFLOAT4X4 worldMatrix;
        DirectX::XMFLOAT4X4 worldInverseTranspose;
        DirectX::XMFLOAT4 color;
    };

    struct GlobalCBufferLayout
    {
        DirectX::XMFLOAT4X4 view;
        DirectX::XMFLOAT4X4 viewProjection;
    };

public:
    explicit RenderService(wxWindow* window);

    RenderService(const RenderService&) = delete;

    RenderService(RenderService&&) = delete;

    virtual ~RenderService();

    void Render();

    void ResizeTarget(const wxSize& size);

    GUID AddObject(ObjectType type);

    GUID AddObject(const GUID& meshId);

    void RemoveObject(const GUID& id);

    void SetObjectType(const GUID& id, ObjectType type);

    void SetObjectMesh(const GUID& id, const GUID& meshId);

    bool SetObjectRenderPass(const GUID& id, RenderPassKind renderPass);

    bool SetObjectRenderPass(const GUID& id, const GUID& customPassId);

    void SetObjectPosition(const GUID& id, const DirectX::XMFLOAT3& position);

    std::optional<DirectX::XMFLOAT3> GetObjectPosition(const GUID& id);

    void SetObjectColor(const GUID& id, const DirectX::XMFLOAT3& color);

    std::optional<DirectX::XMFLOAT3> GetObjectColor(const GUID& id);

    void SetObjectScale(const GUID& id, const DirectX::XMFLOAT3& scale);

    std::optional<DirectX::XMFLOAT3> GetObjectScale(const GUID& id);

    void SetObjectOpacity(const GUID& id, float opacity);

    std::optional<float> GetObjectOpacity(const GUID& id);

    void SetObjectRotate(const GUID& id, const DirectX::XMFLOAT3& rotate);

    std::optional<DirectX::XMFLOAT3> GetObjectRotate(const GUID& id);

    void SetCamera(const DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& rotate);

    void GetCamera(DirectX::XMFLOAT3& position, DirectX::XMFLOAT3& rotate);

    void SetProjection(float nearZ, float farZ);

    void GetProjection(float& nearZ, float& farZ);

    D3D11Service& GetD3DService();

    const DirectX::XMUINT2& GetViewport() const;

    ID3D11RenderTargetView* GetRenderTargetView();

    ID3D11DepthStencilView* GetDepthStencolView();

protected:
    void UpdateCBuffer();

    Object* FindObject(const GUID& id);

private:
    void InitializeDepthBuffer(const DirectX::XMUINT2& size);

    void InitializeDepthBuffer(UINT w, UINT h) { InitializeDepthBuffer({ w, h }); }

    void InitializeCamera();

    void InitializeVertexShader();

    void InitializeGlobalCBuffer();

    void InitializeSimpleMesh();

protected:
    ID3D11RenderTargetView* m_pRtv;
    D3D11Service m_d3d11Service;
    MeshService m_meshService;

private:
    std::atomic_size_t m_tick;
    std::vector<Object> m_objectList;
    std::vector<ID3D11Buffer*> m_cbufferList;
    ID3D11DepthStencilView* m_pDsv;
    ID3D11Texture2D* m_pDepthBuffer;
    ID3D11VertexShader* m_pStaticMeshVertexShader;
    ID3D11InputLayout* m_pStaticMeshInputLayout;
    ID3D11Buffer* m_pGlobalCBuffer;
    std::vector<std::tuple<GUID, IRenderPass*>> m_renderer;

    struct
    {
        DirectX::XMFLOAT3 position;
        DirectX::XMFLOAT3 rotate;
    } m_camera;

    float m_nearZ;
    float m_farZ;
    float m_fov;

    DirectX::XMUINT2 m_viewport;
};

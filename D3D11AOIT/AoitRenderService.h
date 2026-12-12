#pragma once
#include "RenderService.h"
#include <vector>
#include <unordered_map>
#include <atomic>

enum class ObjectType
{
    Cube,
    Sphere,
    Cylinder
};

class AoitRenderService :
    public RenderService
{
    struct Object
    {
        GUID id;
        ObjectType kind;
        size_t prevTick;
        size_t updateTick;
        DirectX::XMFLOAT3 color;
        DirectX::XMFLOAT3 position;
        DirectX::XMFLOAT3 scale;
        float opacity;
    };

    struct ObjectCBufferLayout
    {
        DirectX::XMFLOAT4 color;
        DirectX::XMFLOAT3 position;
        DirectX::XMFLOAT3 scale;
    };

public:
    explicit AoitRenderService(wxWindow* window);

    ~AoitRenderService() override;

    void Render() override;

    GUID AddObject(ObjectType type);

    void RemoveObject(const GUID& id);

    void SetObjectType(const GUID& id, ObjectType type);

    void SetObjectPosition(const GUID& id, const DirectX::XMFLOAT3& position);

    void SetObjectColor(const GUID& id, const DirectX::XMFLOAT3& color);

    void SetObjectScale(const GUID& id, const DirectX::XMFLOAT3& scale);

    void SetObjectOpacity(const GUID& id, float opacity);

    void ResizeTarget(const wxSize& size) override;

protected:
    Object* FindObject(const GUID& id);

    void InitializeDepthBuffer(const DirectX::XMUINT2& size);

    void InitializeDepthBuffer(UINT w, UINT h) { InitializeDepthBuffer({w, h}); }
private:
    std::atomic_size_t m_tick;
    std::vector<Object> m_objectList;
    std::vector<ID3D11Buffer*> m_cbufferList;
    ID3D11DepthStencilView* m_pDsv;
    ID3D11Texture2D* m_pDepthBuffer;
};

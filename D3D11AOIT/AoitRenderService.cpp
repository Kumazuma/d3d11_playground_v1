#include "framework.h"
#include "AoitRenderService.h"
#include <cmath>
#include <stdexcept>

// {F81A8570-BB1B-497C-8274-6324CB47880C}
constexpr GUID CUBE_ID =
{ 0xf81a8570, 0xbb1b, 0x497c,{ 0x82, 0x74, 0x63, 0x24, 0xcb, 0x47, 0x88, 0xc } };

// {2B535ACA-8779-4B3D-95DF-8202FF11FB2A}
constexpr GUID SPHERE_ID =
{ 0x2b535aca, 0x8779, 0x4b3d,{ 0x95, 0xdf, 0x82, 0x2, 0xff, 0x11, 0xfb, 0x2a } };

// {5F31CF9D-A118-4DD7-9153-042D0A9CEDF0}
constexpr GUID CYLINDER_ID =
{ 0x5f31cf9d, 0xa118, 0x4dd7,{ 0x91, 0x53, 0x4, 0x2d, 0xa, 0x9c, 0xed, 0xf0 } };

AoitRenderService::AoitRenderService(wxWindow* window)
    : RenderService(window)
    , m_tick(0)
    , m_pDsv(nullptr)
    , m_pDepthBuffer(nullptr)
{
    auto clientSize = window->GetSize();
    InitializeDepthBuffer(clientSize.x, clientSize.y);
    const auto registerMesh = [this](const GUID& id, const std::vector<StaticMesh>& vertices,
                                     const std::vector<UINT>& indices)
    {
        if (!m_meshService.RegisterStaticMesh(id, vertices, indices))
            throw std::runtime_error("Failed to register built-in mesh");
    };

    constexpr float radius = 0.5f;
    constexpr UINT segments = 32;
    constexpr UINT stacks = 16;
    const DirectX::XMFLOAT3 normals[] = {
        {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}
    };
    const DirectX::XMFLOAT3 tangents[] = {
        {0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}
    };
    const DirectX::XMFLOAT2 corners[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};

    std::vector<StaticMesh> vertices;
    std::vector<UINT> indices;
    for (UINT face = 0; face < 6; ++face)
    {
        using namespace DirectX;
        const XMVECTOR normal = XMLoadFloat3(&normals[face]);
        const XMVECTOR tangent = XMLoadFloat3(&tangents[face]);
        const XMVECTOR bitangent = XMVector3Cross(normal, tangent);
        const UINT base = static_cast<UINT>(vertices.size());
        for (const auto& uv : corners)
        {
            const XMVECTOR offset = XMVectorAdd(XMVectorScale(tangent, uv.x - 0.5f),
                                                XMVectorScale(bitangent, uv.y - 0.5f));
            StaticMesh vertex{{}, normals[face], uv};
            XMStoreFloat3(&vertex.position, XMVectorAdd(XMVectorScale(normal, radius), offset));
            vertices.push_back(vertex);
        }
        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    registerMesh(CUBE_ID, vertices, indices);

    vertices.clear();
    indices.clear();
    for (UINT row = 0; row <= stacks; ++row)
    {
        const float v = static_cast<float>(row) / stacks;
        const float latitude = v * DirectX::XM_PI;
        const float ring = (row == 0 || row == stacks) ? 0.0f : std::sin(latitude);
        for (UINT column = 0; column <= segments; ++column)
        {
            const float u = static_cast<float>(column) / segments;
            const float angle = (column % segments) * DirectX::XM_2PI / segments;
            const DirectX::XMFLOAT3 normal{ring * std::cos(angle), std::cos(latitude), ring * std::sin(angle)};
            vertices.push_back({{radius * normal.x, radius * normal.y, radius * normal.z}, normal, {u, v}});
            if (row < stacks && column < segments)
            {
                const UINT top = row * (segments + 1) + column;
                const UINT bottom = top + segments + 1;
                if (row != 0)
                    indices.insert(indices.end(), {top, top + 1, bottom});
                if (row + 1 != stacks)
                    indices.insert(indices.end(), {top + 1, bottom + 1, bottom});
            }
        }
    }
    registerMesh(SPHERE_ID, vertices, indices);

    vertices.clear();
    indices.clear();
    for (UINT column = 0; column <= segments; ++column)
    {
        const float u = static_cast<float>(column) / segments;
        const float angle = (column % segments) * DirectX::XM_2PI / segments;
        const DirectX::XMFLOAT3 normal{std::cos(angle), 0, std::sin(angle)};
        vertices.push_back({{radius * normal.x, radius, radius * normal.z}, normal, {u, 0}});
        vertices.push_back({{radius * normal.x, -radius, radius * normal.z}, normal, {u, 1}});
        if (column < segments)
        {
            const UINT top = column * 2;
            indices.insert(indices.end(), {top, top + 2, top + 1, top + 2, top + 3, top + 1});
        }
    }

    for (const float sign : {1.0f, -1.0f})
    {
        const UINT center = static_cast<UINT>(vertices.size());
        const float y = sign * radius;
        const DirectX::XMFLOAT3 normal{0, sign, 0};
        vertices.push_back({{0, y, 0}, normal, {0.5f, 0.5f}});
        for (UINT column = 0; column < segments; ++column)
        {
            const float angle = column * DirectX::XM_2PI / segments;
            const float x = std::cos(angle);
            const float z = std::sin(angle);
            vertices.push_back({{radius * x, y, radius * z}, normal, {0.5f + 0.5f * x, 0.5f + 0.5f * z}});
            const UINT current = center + 1 + column;
            const UINT next = center + 1 + (column + 1) % segments;
            if (sign > 0)
                indices.insert(indices.end(), {center, next, current});
            else
                indices.insert(indices.end(), {center, current, next});
        }
    }
    registerMesh(CYLINDER_ID, vertices, indices);
}

AoitRenderService::~AoitRenderService()
{
    for (auto it : m_cbufferList)
    {
        it->Release();
    }

    m_cbufferList.clear();

    if (m_pDepthBuffer != nullptr)
    {
        m_pDepthBuffer->Release();
    }

    if (m_pDsv != nullptr)
    {
        m_pDsv->Release();
    }
}

void AoitRenderService::Render()
{
    auto context = m_d3d11Service.GetContext();
    auto it = m_objectList.begin();
    for (; it != m_objectList.end(); ++it)
    {
        // Update the constant buffer for the object
        auto& obj = *it;
        if (obj.updateTick == obj.prevTick)
            continue;

        obj.updateTick = obj.prevTick;
        auto index = std::distance(m_objectList.begin(), it);
        auto cbuffer = m_cbufferList.at(index);
        D3D11_MAPPED_SUBRESOURCE mappedResource{};
        context->Map(cbuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
        auto layout = reinterpret_cast<ObjectCBufferLayout*>(mappedResource.pData);
        layout->color = DirectX::XMFLOAT4(obj.color.x, obj.color.y, obj.color.z, obj.opacity);
        layout->position = obj.position;
        layout->scale = obj.scale;

        context->Unmap(cbuffer, 0);
    }

    context->ClearRenderTargetView(m_pRtv, std::to_array({0.5f, 0.5f, 1.0f, 1.0f}).data());

    auto swapChain = m_d3d11Service.GetSwapChain();
    swapChain->Present(1, 0);
}

GUID AoitRenderService::AddObject(ObjectType type)
{
    GUID newGuid;
    // Generate a new GUID for the object
    CoCreateGuid(&newGuid);

    if (m_objectList.size() == m_cbufferList.size())
    {
        // Create a new constant buffer for the object
        HRESULT hr{};
        ID3D11Buffer* cbuffer = nullptr;
        CD3D11_BUFFER_DESC cbufferDesc(sizeof(ObjectCBufferLayout), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
        auto device = m_d3d11Service.GetDevice();
        hr = device->CreateBuffer(&cbufferDesc, nullptr, &cbuffer);
        assert(SUCCEEDED(hr));
        if (FAILED(hr))
        {
            // Handle error
            return GUID{};
        }

        m_cbufferList.push_back(cbuffer);
    }

    // Create the object and add it to the list
    Object obj;
    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj.id = newGuid;
    obj.kind = type;
    obj.color = DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f); // Default color
    obj.position = DirectX::XMFLOAT3(0.0f, 1.0f, 0.0f); // Default position
    obj.opacity = 1.0f; // Default opacity
    obj.updateTick = tick;
    obj.prevTick = tick - 1;
    
    m_objectList.push_back(obj);

    return newGuid;
}

void AoitRenderService::RemoveObject(const GUID& id)
{
    for (auto it = m_objectList.begin(); it != m_objectList.end(); ++it)
    {
        if (it->id != id)
            continue;

        m_objectList.erase(it);
        break;
    }
}

void AoitRenderService::SetObjectType(const GUID& id, ObjectType type)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->kind = type;
}

void AoitRenderService::SetObjectPosition(const GUID& id, const DirectX::XMFLOAT3& position)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->position = position;
}

void AoitRenderService::SetObjectColor(const GUID& id, const DirectX::XMFLOAT3& color)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->color = color;
}

void AoitRenderService::SetObjectScale(const GUID& id, const DirectX::XMFLOAT3& scale)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->scale = scale;
}

void AoitRenderService::SetObjectOpacity(const GUID& id, float opacity)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->opacity = opacity;
}

void AoitRenderService::ResizeTarget(const wxSize& size)
{
    RenderService::ResizeTarget(size);
    InitializeDepthBuffer(size.x, size.y);
}

auto AoitRenderService::FindObject(const GUID& id) -> Object*
{
    for (auto& obj : m_objectList)
    {
        if (obj.id != id)
            continue;

        return &obj;
    }

    return nullptr;
}

void AoitRenderService::InitializeDepthBuffer(const DirectX::XMUINT2& size)
{
    if(m_pDsv != nullptr)
    {
        m_pDsv->Release();
        m_pDsv = nullptr;
    }

    if (m_pDepthBuffer != nullptr)
    {
        m_pDepthBuffer->Release();
        m_pDepthBuffer = nullptr;
    }

    HRESULT hr{};
    CD3D11_TEXTURE2D_DESC depthBufferDesc(DXGI_FORMAT_D32_FLOAT_S8X24_UINT, size.x, size.y, 1, 0, D3D11_BIND_DEPTH_STENCIL, D3D11_USAGE_DEFAULT);
    auto device = m_d3d11Service.GetDevice();
    hr = device->CreateTexture2D(&depthBufferDesc, nullptr, &m_pDepthBuffer);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create depth buffer");
    }

    hr = device->CreateDepthStencilView(m_pDepthBuffer, nullptr, &m_pDsv);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create depth stencil view");
    }
}

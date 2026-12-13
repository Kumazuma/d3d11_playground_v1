#include "framework.h"
#include "RenderService.h"
#include <wrl.h>
#include "AoitRenderPass.h"

#include "StaticMeshVertexBytecode.h"

using namespace Microsoft::WRL;
using namespace DirectX;

// {F81A8570-BB1B-497C-8274-6324CB47880C}
constexpr GUID CUBE_ID =
{ 0xf81a8570, 0xbb1b, 0x497c,{ 0x82, 0x74, 0x63, 0x24, 0xcb, 0x47, 0x88, 0xc } };

// {2B535ACA-8779-4B3D-95DF-8202FF11FB2A}
constexpr GUID SPHERE_ID =
{ 0x2b535aca, 0x8779, 0x4b3d,{ 0x95, 0xdf, 0x82, 0x2, 0xff, 0x11, 0xfb, 0x2a } };

// {5F31CF9D-A118-4DD7-9153-042D0A9CEDF0}
constexpr GUID CYLINDER_ID =
{ 0x5f31cf9d, 0xa118, 0x4dd7,{ 0x91, 0x53, 0x4, 0x2d, 0xa, 0x9c, 0xed, 0xf0 } };

// {910093D0-E15D-4233-8741-534FDB17ED24}
constexpr GUID DEFERRED_RENDER_PASS_ID =
{ 0x910093d0, 0xe15d, 0x4233,{ 0x87, 0x41, 0x53, 0x4f, 0xdb, 0x17, 0xed, 0x24 } };

// {E48110EE-99E4-478C-A364-6D9E48A23453}
constexpr GUID AOIT_RENDER_PASS_ID =
{ 0xe48110ee, 0x99e4, 0x478c,{ 0xa3, 0x64, 0x6d, 0x9e, 0x48, 0xa2, 0x34, 0x53 } };

RenderService::RenderService(wxWindow* window)
    : m_pRtv(nullptr)
    , m_d3d11Service()
    , m_meshService(&m_d3d11Service)
    , m_tick(0)
    , m_pDsv(nullptr)
    , m_pDepthBuffer(nullptr)
    , m_pStaticMeshVertexShader(nullptr)
    , m_pStaticMeshInputLayout(nullptr)
    , m_nearZ(0.1f)
    , m_farZ(100.0f)
    , m_fov(XMConvertToRadians(60.f))
{
    auto clientSize = window->GetClientSize();
    m_viewport = DirectX::XMUINT2(clientSize.x, clientSize.y);
    m_d3d11Service.BindWindow(window);

    ComPtr<ID3D11Texture2D> backBufferPtr;
    auto swapChain = m_d3d11Service.GetSwapChain();

    swapChain->GetBuffer(0, __uuidof(backBufferPtr), &backBufferPtr);

    auto device = m_d3d11Service.GetDevice();
    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc{};
    rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    device->CreateRenderTargetView(backBufferPtr.Get(), &rtvDesc, &m_pRtv);

    InitializeDepthBuffer(clientSize.x, clientSize.y);
    InitializeVertexShader();
    InitializeGlobalCBuffer();
    InitializeCamera();
    InitializeSimpleMesh();

    m_renderer.emplace_back(AOIT_RENDER_PASS_ID, new AoitRenderPass{ this });
}

RenderService::~RenderService()
{
    for (auto& it : m_cbufferList)
    {
        SafeRelease(it);
    }

    for (auto& tuple : m_renderer)
    {
        auto pRenderPass = std::get<1>(tuple);
        delete pRenderPass;
    }

    if (m_pRtv != nullptr)
    {
        m_pRtv->Release();
    }

    m_cbufferList.clear();
    SafeRelease(m_pDsv);
    SafeRelease(m_pDepthBuffer);
    SafeRelease(m_pStaticMeshVertexShader);
    SafeRelease(m_pStaticMeshInputLayout);
    SafeRelease(m_pGlobalCBuffer);
}

void RenderService::Render()
{
    UpdateCBuffer();

    auto context = m_d3d11Service.GetContext();
    D3D11_VIEWPORT viewPort{ 0.f, 0.f, static_cast<float>(m_viewport.x), static_cast<float>(m_viewport.y), 0.f, 1.f };
    context->ClearState();
    context->ClearRenderTargetView(m_pRtv, std::to_array({ 0.1f, 0.1f, 0.1f, 1.0f }).data());
    context->ClearDepthStencilView(m_pDsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.f, 0);
    context->VSSetShader(m_pStaticMeshVertexShader, nullptr, 0);
    context->IASetInputLayout(m_pStaticMeshInputLayout);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->RSSetViewports(1, &viewPort);

    UINT offset = 0;
    UINT stride = sizeof(StaticMesh);
    for (auto& tuple : m_renderer)
    {
        auto& passId = std::get<0>(tuple);
        auto pRenderPass = std::get<1>(tuple);
        pRenderPass->OnBeforeRender();

        // Static Mesh, Fill Surface
        context->VSSetShader(m_pStaticMeshVertexShader, nullptr, 0);
        context->IASetInputLayout(m_pStaticMeshInputLayout);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        for (auto& obj : m_objectList)
        {
            if (obj.renderPass != passId)
                continue;

            auto mesh = m_meshService.GetStaticMesh(obj.mesh);
            if (mesh == nullptr)
                continue;

            context->IASetVertexBuffers(0, 1, &mesh->pVertexBuffer, &stride, &offset);
            context->IASetIndexBuffer(mesh->pIndexBuffer, DXGI_FORMAT_R32_UINT, 0);

            auto index = std::distance(m_objectList.data(), &obj);
            auto cbuffer = m_cbufferList.at(index);

            auto constants = std::to_array({ cbuffer, m_pGlobalCBuffer });
            context->VSSetConstantBuffers(0, constants.size(), constants.data());
            context->PSSetConstantBuffers(0, constants.size(), constants.data());
            context->DrawIndexed(mesh->indexCount, 0, 0);
        }

        pRenderPass->OnAfterRender();
    }

    m_d3d11Service.GetSwapChain()->Present(0, 0);
}

void RenderService::ResizeTarget(const wxSize& size)
{
    for (auto& tuple : m_renderer)
    {
        auto pRenderPass = std::get<1>(tuple);
        pRenderPass->OnBeforeChangedViewport();
    }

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
    InitializeDepthBuffer(size.x, size.y);
    m_viewport = XMUINT2(size.x, size.y);

    for (auto& tuple : m_renderer)
    {
        auto pRenderPass = std::get<1>(tuple);
        pRenderPass->OnAfterChangedViewport();
    }
}

auto RenderService::FindObject(const GUID& id) -> Object*
{
    for (auto& obj : m_objectList)
    {
        if (obj.id != id)
            continue;

        return &obj;
    }

    return nullptr;
}

void RenderService::InitializeDepthBuffer(const DirectX::XMUINT2& size)
{
    if (m_pDsv != nullptr)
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

void RenderService::InitializeVertexShader()
{
    HRESULT hr;
    auto device = m_d3d11Service.GetDevice();
    hr = device->CreateVertexShader(STATIC_MESH_VERTEX_BYTECODES, sizeof(STATIC_MESH_VERTEX_BYTECODES), nullptr, &m_pStaticMeshVertexShader);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create vertex shader");
    }

    std::array inputLayoutDesc = {
        D3D11_INPUT_ELEMENT_DESC{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(StaticMesh, position), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        D3D11_INPUT_ELEMENT_DESC{ "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(StaticMesh, normal), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        D3D11_INPUT_ELEMENT_DESC{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(StaticMesh, texcoord), D3D11_INPUT_PER_VERTEX_DATA, 0 }
    };

    hr = device->CreateInputLayout(inputLayoutDesc.data(), inputLayoutDesc.size(), STATIC_MESH_VERTEX_BYTECODES, sizeof(STATIC_MESH_VERTEX_BYTECODES), &m_pStaticMeshInputLayout);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create input layout");
    }
}

void RenderService::InitializeGlobalCBuffer()
{
    HRESULT hr;
    auto device = m_d3d11Service.GetDevice();
    CD3D11_BUFFER_DESC cbufferDesc(sizeof(GlobalCBufferLayout), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    hr = device->CreateBuffer(&cbufferDesc, nullptr, &m_pGlobalCBuffer);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create global constant buffer");
    }
}

void RenderService::InitializeSimpleMesh()
{
    const auto registerMesh = [this](const GUID& id, const std::vector<StaticMesh>& vertices,
        const std::vector<UINT>& indices)
        {
            if (!m_meshService.RegisterStaticMesh(id, vertices, indices))
                throw std::runtime_error("Failed to register built-in mesh");
        };

    constexpr float radius = 0.5f;
    constexpr UINT segments = 32;
    constexpr UINT stacks = 16;
    const XMFLOAT3 normals[] = {
        { 1, 0, 0 },{ -1, 0, 0 },{ 0, 1, 0 },{ 0, -1, 0 },{ 0, 0, 1 },{ 0, 0, -1 }
    };
    const XMFLOAT3 tangents[] = {
        { 0, 0, -1 },{ 0, 0, 1 },{ 1, 0, 0 },{ 1, 0, 0 },{ 1, 0, 0 },{ -1, 0, 0 }
    };
    const XMFLOAT2 corners[] = { { 0, 0 },{ 1, 0 },{ 1, 1 },{ 0, 1 } };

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
            StaticMesh vertex{ {}, normals[face], uv };
            XMStoreFloat3(&vertex.position, XMVectorAdd(XMVectorScale(normal, radius), offset));
            vertices.push_back(vertex);
        }
        indices.insert(indices.end(), { base, base + 1, base + 2, base, base + 2, base + 3 });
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
            const DirectX::XMFLOAT3 normal{ ring * std::cos(angle), std::cos(latitude), ring * std::sin(angle) };
            vertices.push_back({ { radius * normal.x, radius * normal.y, radius * normal.z }, normal,{ u, v } });
            if (row < stacks && column < segments)
            {
                const UINT top = row * (segments + 1) + column;
                const UINT bottom = top + segments + 1;
                if (row != 0)
                {
                    indices.insert(indices.end(), { top, top + 1, bottom });
                }

                if (row + 1 != stacks)
                {
                    indices.insert(indices.end(), { top + 1, bottom + 1, bottom });
                }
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
        const DirectX::XMFLOAT3 normal{ std::cos(angle), 0, std::sin(angle) };
        vertices.push_back({ { radius * normal.x, radius, radius * normal.z }, normal,{ u, 0 } });
        vertices.push_back({ { radius * normal.x, -radius, radius * normal.z }, normal,{ u, 1 } });
        if (column < segments)
        {
            const UINT top = column * 2;
            indices.insert(indices.end(), { top, top + 2, top + 1, top + 2, top + 3, top + 1 });
        }
    }

    for (const float sign : {1.0f, -1.0f})
    {
        const UINT center = static_cast<UINT>(vertices.size());
        const float y = sign * radius;
        const DirectX::XMFLOAT3 normal{ 0, sign, 0 };
        vertices.push_back({ { 0, y, 0 }, normal,{ 0.5f, 0.5f } });
        for (UINT column = 0; column < segments; ++column)
        {
            const float angle = column * DirectX::XM_2PI / segments;
            const float x = std::cos(angle);
            const float z = std::sin(angle);
            vertices.push_back({ { radius * x, y, radius * z }, normal,{ 0.5f + 0.5f * x, 0.5f + 0.5f * z } });
            const UINT current = center + 1 + column;
            const UINT next = center + 1 + (column + 1) % segments;
            if (sign > 0)
            {
                indices.insert(indices.end(), { center, next, current });
            }
            else
            {
                indices.insert(indices.end(), { center, current, next });
            }
        }
    }

    registerMesh(CYLINDER_ID, vertices, indices);
}

void RenderService::InitializeCamera()
{
    auto vTarget = XMVectorSet(0.0f, 0.0f, 0.0f, 0.0f);
    auto vEye = XMVectorSet(0.0f, 1.0f, -1.0f, 0.0f);
    auto vForward = XMVector3Normalize(vTarget - vEye);

    XMFLOAT3 forward;
    XMStoreFloat3(&forward, vForward);
    auto h = std::sqrt(forward.x * forward.x + forward.z * forward.z);
    auto p = std::atan2(-forward.y, h);
    auto y = std::atan2(forward.x, forward.z);

    m_camera.position = XMFLOAT3(0.0f, 1.0f, -1.0f);
    m_camera.rotate = XMFLOAT3(p, y, 0.0f);
}


GUID RenderService::AddObject(ObjectType type)
{
    switch (type)
    {
    case ObjectType::Cube:
        return AddObject(CUBE_ID);
    case ObjectType::Cylinder:
        return AddObject(CYLINDER_ID);
    case ObjectType::Sphere:
        return AddObject(SPHERE_ID);
    }

    return {};
}

GUID RenderService::AddObject(const GUID& meshId)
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


    // 임시로 AOIT로 지정
    obj.renderPass = AOIT_RENDER_PASS_ID;
    obj.mesh = meshId;
    obj.color = XMFLOAT3(1.0f, 1.0f, 1.0f); // Default color
    obj.position = XMFLOAT3(0.0f, 0.0f, 0.0f); // Default position
    obj.rotate = XMFLOAT3(0.0f, 0.0f, 0.0f); // Default rotation
    obj.scale = XMFLOAT3(1.0f, 1.0f, 1.0f); // Default scale
    obj.opacity = 1.0f; // Default opacity
    obj.updateTick = tick;
    obj.prevTick = tick - 1;

    m_objectList.push_back(obj);

    return newGuid;

}

void RenderService::RemoveObject(const GUID& id)
{
    for (auto it = m_objectList.begin(); it != m_objectList.end(); ++it)
    {
        if (it->id != id)
            continue;

        m_objectList.erase(it);
        break;
    }
}

void RenderService::SetObjectType(const GUID& id, ObjectType type)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    switch (type)
    {
    case ObjectType::Cube:
        obj->mesh = CUBE_ID;
        break;
    case ObjectType::Cylinder:
        obj->mesh = CYLINDER_ID;
        break;
    case ObjectType::Sphere:
        obj->mesh = SPHERE_ID;
        break;
    }
}

void RenderService::SetObjectMesh(const GUID& id, const GUID& meshId)
{
    auto obj = FindObject(id);
    if (obj->mesh != meshId)
        obj->mesh = meshId;
}

bool RenderService::SetObjectRenderPass(const GUID& id, RenderPassKind renderPass)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return false;

    switch (renderPass)
    {
    case RenderPassKind::Custom:
        if (obj->renderPass == DEFERRED_RENDER_PASS_ID || obj->renderPass == AOIT_RENDER_PASS_ID)
            return false;

        return true;
    case RenderPassKind::Deferred:
        obj->renderPass = DEFERRED_RENDER_PASS_ID;
        break;
    case RenderPassKind::TransparentForward:
        obj->renderPass = AOIT_RENDER_PASS_ID;
        break;
    }

    return true;
}

bool RenderService::SetObjectRenderPass(const GUID& id, const GUID& customPassId)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return false;

    obj->renderPass = customPassId;
    return true;
}

void RenderService::SetObjectPosition(const GUID& id, const DirectX::XMFLOAT3& position)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->position = position;
}

std::optional<XMFLOAT3> RenderService::GetObjectPosition(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<XMFLOAT3>{obj->position} : std::nullopt;
}

void RenderService::SetObjectColor(const GUID& id, const DirectX::XMFLOAT3& color)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->color = color;
}

std::optional<DirectX::XMFLOAT3> RenderService::GetObjectColor(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<XMFLOAT3>{obj->color} : std::nullopt;
}

void RenderService::SetObjectScale(const GUID& id, const DirectX::XMFLOAT3& scale)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->scale = scale;
}

std::optional<DirectX::XMFLOAT3> RenderService::GetObjectScale(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<XMFLOAT3>{obj->scale} : std::nullopt;
}

void RenderService::SetObjectOpacity(const GUID& id, float opacity)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->opacity = opacity;
}

std::optional<float> RenderService::GetObjectOpacity(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<float>{obj->opacity} : std::nullopt;
}

void RenderService::SetObjectRotate(const GUID& id, const DirectX::XMFLOAT3& rotate)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->rotate = rotate;
}

std::optional<DirectX::XMFLOAT3> RenderService::GetObjectRotate(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<XMFLOAT3>{obj->rotate} : std::nullopt;
}

void RenderService::SetCamera(const DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& rotate)
{
    m_camera.position = position;
    m_camera.rotate = rotate;
}

void RenderService::GetCamera(DirectX::XMFLOAT3& position, DirectX::XMFLOAT3& rotate)
{
    position = m_camera.position;
    rotate = m_camera.rotate;
}

void RenderService::SetProjection(float nearZ, float farZ)
{
    m_nearZ = nearZ;
    m_farZ = farZ;
}

void RenderService::GetProjection(float& nearZ, float& farZ)
{
    nearZ = m_nearZ;
    farZ = m_farZ;
}

D3D11Service& RenderService::GetD3DService()
{
    return m_d3d11Service;
}

const DirectX::XMUINT2& RenderService::GetViewport() const
{
    return m_viewport;
}

ID3D11RenderTargetView* RenderService::GetRenderTargetView()
{
    return m_pRtv;
}

ID3D11DepthStencilView* RenderService::GetDepthStencolView()
{
    return m_pDsv;
}

void RenderService::UpdateCBuffer()
{

    auto context = m_d3d11Service.GetContext();
    D3D11_MAPPED_SUBRESOURCE mappedResource{};

    {
        context->Map(m_pGlobalCBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
        auto layout = reinterpret_cast<GlobalCBufferLayout*>(mappedResource.pData);
        auto vEye = XMLoadFloat3(&m_camera.position);
        auto mRotation = XMMatrixRotationRollPitchYaw(
            m_camera.rotate.x, m_camera.rotate.y, m_camera.rotate.z);

        auto vTarget = vEye + XMVector3TransformNormal(XMVectorSet(0, 0, 1, 0), mRotation);
        auto vUp = XMVector3TransformNormal(XMVectorSet(0, 1, 0, 0), mRotation);
        auto mView = XMMatrixLookAtLH(vEye, vTarget, vUp);


        float aspectRatio = static_cast<float>(m_viewport.x) / m_viewport.y;
        auto mProjection = XMMatrixPerspectiveFovLH(m_fov, aspectRatio, m_nearZ, m_farZ);

        XMStoreFloat4x4(&layout->view, XMMatrixTranspose(mView));
        XMStoreFloat4x4(&layout->viewProjection, XMMatrixTranspose(mView * mProjection));

        context->Unmap(m_pGlobalCBuffer, 0);
    }

    auto it = m_objectList.begin();
    for (; it != m_objectList.end(); ++it)
    {
        // Update the constant buffer for the object
        auto& obj = *it;
        if (obj.updateTick == obj.prevTick)
            continue;

        obj.prevTick = obj.updateTick;
        auto index = std::distance(m_objectList.begin(), it);
        auto cbuffer = m_cbufferList.at(index);
        context->Map(cbuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
        auto layout = reinterpret_cast<ObjectCBufferLayout*>(mappedResource.pData);
        layout->color = XMFLOAT4(obj.color.x, obj.color.y, obj.color.z, obj.opacity);
        auto world = XMMatrixScaling(obj.scale.x, obj.scale.y, obj.scale.z) *
            XMMatrixRotationRollPitchYaw(obj.rotate.x, obj.rotate.y, obj.rotate.z) *
            XMMatrixTranslation(obj.position.x, obj.position.y, obj.position.z);

        world = XMMatrixTranspose(world);
        XMStoreFloat4x4(&layout->worldMatrix, world);

        auto worldInverse = XMMatrixInverse(nullptr, world);
        XMStoreFloat4x4(&layout->worldInverseTranspose, worldInverse);

        context->Unmap(cbuffer, 0);
    }
}

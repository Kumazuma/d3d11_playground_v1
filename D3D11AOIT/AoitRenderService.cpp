#include "framework.h"
#include "AoitRenderService.h"
#include "StaticMeshVertexBytecode.h"
#include "AoitPixelShaderBytecode.h"
#include "AoitResolvePixelShader.h"
#include "AoitSimpleVsBc.h"
#include <span>
#include <cmath>
#include <stdexcept>
#include <wrl.h>

using namespace DirectX;
using namespace Microsoft::WRL;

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
    , m_pStaticMeshVertexShader(nullptr)
    , m_pStaticMeshInputLayout(nullptr)
    , m_pPixelShader(nullptr)
    , m_nearZ(0.1f)
    , m_farZ(100.0f)
    , m_fov(XMConvertToRadians(60.f))
    , m_pAoitDepthTexture{}
    , m_pAoitRedColorTexture{}
    , m_pAoitGreenColorTexture{}
    , m_pAoitBlueColorTexture{}
    , m_pAoitAlphaColorTexture{}
    , m_pAoitNodeCountTexture{}
    , m_uavPtrAoit{}
    , m_srvPtrAoit{}
    , m_pDepthState{}
{
    auto clientSize = window->GetSize();
    m_viewport = DirectX::XMUINT2(clientSize.x, clientSize.y);
    InitializeDepthBuffer(clientSize.x, clientSize.y);
    InitializeVertexShader();
    InitializePixelShader();
    InitializeGlobalCBuffer();
    ResetAoitResource(clientSize.x, clientSize.y);
    InitializeCamera();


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
        {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}
    };
    const XMFLOAT3 tangents[] = {
        {0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}
    };
    const XMFLOAT2 corners[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};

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
                {
                    indices.insert(indices.end(), {top, top + 1, bottom});
                }

                if (row + 1 != stacks)
                {
                    indices.insert(indices.end(), {top + 1, bottom + 1, bottom});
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
            {
                indices.insert(indices.end(), {center, next, current});
            }
            else
            {
                indices.insert(indices.end(), {center, current, next});
            }
        }
    }
    registerMesh(CYLINDER_ID, vertices, indices);
}

static const auto safeRelease = [](auto& ptr)
    {
        if (ptr != nullptr)
        {
            ptr->Release();
            ptr = nullptr;
        }
    };


AoitRenderService::~AoitRenderService()
{
    for (auto& it : m_cbufferList)
    {
        safeRelease(it);
    }


    m_cbufferList.clear();

    safeRelease(m_pDsv);
    safeRelease(m_pDepthBuffer);
    safeRelease(m_pStaticMeshVertexShader);
    safeRelease(m_pStaticMeshInputLayout);
    safeRelease(m_pResolveVertexShader);
    safeRelease(m_pPixelShader);
    safeRelease(m_pPsResolve);
    safeRelease(m_pGlobalCBuffer);
    safeRelease(m_pDepthState);

    ReleaseAoitResource();

}

void AoitRenderService::Render()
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

    context->ClearState();
    context->ClearRenderTargetView(m_pRtv, std::to_array({0.5f, 0.5f, 1.0f, 1.0f}).data());
    context->ClearDepthStencilView(m_pDsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.f, 0);
    context->ClearUnorderedAccessViewUint(m_uavPtrAoit[ID_NODE_COUNT], std::array<UINT, 4>{0, 0, 0, 0}.data());
    context->OMSetDepthStencilState(m_pDepthState, 0);
    context->VSSetShader(m_pStaticMeshVertexShader, nullptr, 0);
    context->PSSetShader(m_pPixelShader, nullptr, 0);
    context->IASetInputLayout(m_pStaticMeshInputLayout);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    auto uavs = std::span<ID3D11UnorderedAccessView*>(m_uavPtrAoit);
    context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, m_pDsv, 0, uavs.size(), uavs.data(), nullptr);
    
    D3D11_VIEWPORT viewPort{0.f, 0.f, static_cast<float>(m_viewport.x), static_cast<float>(m_viewport.y), 0.f, 1.f};
    context->RSSetViewports(1, &viewPort);
    // Render Cube
    const StaticMeshData* mesh = nullptr;

    UINT offset = 0;
    UINT stride = sizeof(StaticMesh);
    mesh = m_meshService.GetStaticMesh(CUBE_ID);
    context->IASetVertexBuffers(0, 1, &mesh->pVertexBuffer, &stride, &offset);
    context->IASetIndexBuffer(mesh->pIndexBuffer, DXGI_FORMAT_R32_UINT, 0);

    it = m_objectList.begin();
    for (; it != m_objectList.end(); ++it)
    {
        auto& obj = *it;
        if (obj.kind != ObjectType::Cube)
            continue;

        auto index = std::distance(m_objectList.begin(), it);
        auto cbuffer = m_cbufferList.at(index);

        auto constants = std::to_array({ cbuffer, m_pGlobalCBuffer });
        context->VSSetConstantBuffers(0, constants.size(), constants.data());
        context->PSSetConstantBuffers(0, constants.size(), constants.data());
        context->DrawIndexed(mesh->indexCount, 0, 0);
    }

    // Render Sphere
    mesh = m_meshService.GetStaticMesh(SPHERE_ID);
    context->IASetVertexBuffers(0, 1, &mesh->pVertexBuffer, &stride, &offset);
    context->IASetIndexBuffer(mesh->pIndexBuffer, DXGI_FORMAT_R32_UINT, 0);

    it = m_objectList.begin();
    for (; it != m_objectList.end(); ++it)
    {
        auto& obj = *it;
        if (obj.kind != ObjectType::Sphere)
            continue;

        auto index = std::distance(m_objectList.begin(), it);
        auto cbuffer = m_cbufferList.at(index);

        auto constants = std::to_array({ cbuffer, m_pGlobalCBuffer });
        context->VSSetConstantBuffers(0, constants.size(), constants.data());
        context->PSSetConstantBuffers(0, constants.size(), constants.data());
        context->DrawIndexed(mesh->indexCount, 0, 0);
    }

    // Render Cylinder
    mesh = m_meshService.GetStaticMesh(CYLINDER_ID);
    context->IASetVertexBuffers(0, 1, &mesh->pVertexBuffer, &stride, &offset);
    context->IASetIndexBuffer(mesh->pIndexBuffer, DXGI_FORMAT_R32_UINT, 0);

    it = m_objectList.begin();
    for (; it != m_objectList.end(); ++it)
    {
        auto& obj = *it;
        if (obj.kind != ObjectType::Cylinder)
            continue;

        auto index = std::distance(m_objectList.begin(), it);
        auto cbuffer = m_cbufferList.at(index);

        auto constants = std::to_array({ cbuffer, m_pGlobalCBuffer });
        context->VSSetConstantBuffers(0, constants.size(), constants.data());
        context->PSSetConstantBuffers(0, constants.size(), constants.data());
        context->DrawIndexed(mesh->indexCount, 0, 0);
    }

    context->VSSetShader(m_pResolveVertexShader, nullptr, 0);
    context->PSSetShader(m_pPsResolve, nullptr, 0);
    context->OMSetRenderTargetsAndUnorderedAccessViews(1, &m_pRtv, m_pDsv, 0, 0, nullptr, nullptr);
    context->PSSetShaderResources(0, m_srvPtrAoit.size(), m_srvPtrAoit.data());
    context->RSSetViewports(1, &viewPort);
    context->Draw(3, 0);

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

std::optional<XMFLOAT3> AoitRenderService::GetObjectPosition(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<XMFLOAT3>{obj->position} : std::nullopt;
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

std::optional<DirectX::XMFLOAT3> AoitRenderService::GetObjectColor(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<XMFLOAT3>{obj->color} : std::nullopt;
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

std::optional<DirectX::XMFLOAT3> AoitRenderService::GetObjectScale(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<XMFLOAT3>{obj->scale} : std::nullopt;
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

std::optional<float> AoitRenderService::GetObjectOpacity(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<float>{obj->opacity} : std::nullopt;
}

void AoitRenderService::SetObjectRotate(const GUID& id, const DirectX::XMFLOAT3& rotate)
{
    auto obj = FindObject(id);
    if (obj == nullptr)
        return;

    auto tick = m_tick.fetch_add(1, std::memory_order_relaxed) + 1;
    obj->updateTick = tick;
    obj->rotate = rotate;
}

std::optional<DirectX::XMFLOAT3> AoitRenderService::GetObjectRotate(const GUID& id)
{
    auto obj = FindObject(id);
    return obj != nullptr ? std::optional<XMFLOAT3>{obj->rotate} : std::nullopt;
}

void AoitRenderService::SetCamera(const DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& rotate)
{
    m_camera.position = position;
    m_camera.rotate = rotate;
}

void AoitRenderService::GetCamera(DirectX::XMFLOAT3& position, DirectX::XMFLOAT3& rotate)
{
    position = m_camera.position;
    rotate = m_camera.rotate;
}

void AoitRenderService::SetProjection(float nearZ, float farZ)
{
    m_nearZ = nearZ;
    m_farZ = farZ;
}

void AoitRenderService::GetProjection(float& nearZ, float& farZ)
{
    nearZ = m_nearZ;
    farZ = m_farZ;
}

void AoitRenderService::ResizeTarget(const wxSize& size)
{
    RenderService::ResizeTarget(size);
    InitializeDepthBuffer(size.x, size.y);
    ResetAoitResource(size.x, size.y);
    m_viewport = DirectX::XMUINT2(size.x, size.y);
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

    if (m_pDepthState == nullptr)
    {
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
    }
}

void AoitRenderService::InitializeVertexShader()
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

    hr = device->CreateVertexShader(AOIT_SIMPLE_VS_BC, sizeof(AOIT_SIMPLE_VS_BC), nullptr, &m_pResolveVertexShader);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create resolve vertex shader");
    }
}

void AoitRenderService::InitializePixelShader()
{
    HRESULT hr;
    auto device = m_d3d11Service.GetDevice();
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

void AoitRenderService::InitializeGlobalCBuffer()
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

void AoitRenderService::InitializeCamera()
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

void AoitRenderService::ResetAoitResource(UINT w, UINT h)
{
    bool needReset = false;
    needReset = needReset || m_pAoitDepthTexture == nullptr;
    if (!needReset)
    {
        D3D11_TEXTURE2D_DESC prevDepthTextureDesc{};
        m_pAoitDepthTexture->GetDesc(&prevDepthTextureDesc);
        needReset = prevDepthTextureDesc.Width < w || prevDepthTextureDesc.Height < h;
    }

    needReset = needReset || m_pAoitRedColorTexture == nullptr;
    if (!needReset)
    {
        D3D11_TEXTURE2D_DESC prevColorTextureDesc{};
        m_pAoitRedColorTexture->GetDesc(&prevColorTextureDesc);
        needReset = prevColorTextureDesc.Width < w || prevColorTextureDesc.Height < h;
    }

    needReset = needReset || m_pAoitNodeCountTexture == nullptr;
    if (!needReset)
    {
        D3D11_TEXTURE2D_DESC prevNodeCountTextureDesc{};
        m_pAoitNodeCountTexture->GetDesc(&prevNodeCountTextureDesc);
        needReset = prevNodeCountTextureDesc.Width < w || prevNodeCountTextureDesc.Height < h;
    }

    if (!needReset)
    {
        // No reset needed
        return;
    }

    ReleaseAoitResource();

    auto device = m_d3d11Service.GetDevice();
    HRESULT hr;
    CD3D11_TEXTURE2D_DESC depthDesc{ DXGI_FORMAT_R32G32B32A32_FLOAT, w, h };
    depthDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    hr  = device->CreateTexture2D(&depthDesc, nullptr, &m_pAoitDepthTexture);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT depth texture");
    }

    CD3D11_TEXTURE2D_DESC colorDesc{DXGI_FORMAT_R8G8B8A8_UNORM, w, h};
    colorDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    hr = device->CreateTexture2D(&colorDesc, nullptr, &m_pAoitRedColorTexture);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT red color texture");
    }

    hr = device->CreateTexture2D(&colorDesc, nullptr, &m_pAoitGreenColorTexture);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT green color texture");
    }

    hr = device->CreateTexture2D(&colorDesc, nullptr, &m_pAoitBlueColorTexture);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT blue color texture");
    }

    hr = device->CreateTexture2D(&colorDesc, nullptr, &m_pAoitAlphaColorTexture);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT alpha color texture");
    }


    CD3D11_TEXTURE2D_DESC nodeCountDesc{ DXGI_FORMAT_R8_UINT, w, h };
    nodeCountDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    hr = device->CreateTexture2D(&nodeCountDesc, nullptr, &m_pAoitNodeCountTexture);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT node count texture");
    }

    CD3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc{ D3D11_UAV_DIMENSION_TEXTURE2D, DXGI_FORMAT_UNKNOWN };
    hr = device->CreateUnorderedAccessView(m_pAoitDepthTexture, nullptr, &m_uavPtrAoit[ID_DEPTH]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT depth unordered access view");
    }

    hr = device->CreateUnorderedAccessView(m_pAoitRedColorTexture, nullptr, &m_uavPtrAoit[ID_RED]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT red color unordered access view");
    }

    hr = device->CreateUnorderedAccessView(m_pAoitGreenColorTexture, nullptr, &m_uavPtrAoit[ID_GREEN]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT green color unordered access view");
    }

    hr = device->CreateUnorderedAccessView(m_pAoitBlueColorTexture, nullptr, &m_uavPtrAoit[ID_BLUE]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT blue color unordered access view");
    }

    hr = device->CreateUnorderedAccessView(m_pAoitAlphaColorTexture, nullptr, &m_uavPtrAoit[ID_ALPHA]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT alpha color unordered access view");
    }

    hr = device->CreateUnorderedAccessView(m_pAoitNodeCountTexture, nullptr, &m_uavPtrAoit[ID_NODE_COUNT]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT node count unordered access view");
    }

    hr = device->CreateShaderResourceView(m_pAoitDepthTexture, nullptr, &m_srvPtrAoit[ID_DEPTH]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT depth shader resource view");
    }

    hr = device->CreateShaderResourceView(m_pAoitRedColorTexture, nullptr, &m_srvPtrAoit[ID_RED]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT red color shader resource view");
    }

    hr = device->CreateShaderResourceView(m_pAoitGreenColorTexture, nullptr, &m_srvPtrAoit[ID_GREEN]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT green color shader resource view");
    }

    hr = device->CreateShaderResourceView(m_pAoitBlueColorTexture, nullptr, &m_srvPtrAoit[ID_BLUE]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT blue color shader resource view");
    }

    hr = device->CreateShaderResourceView(m_pAoitAlphaColorTexture, nullptr, &m_srvPtrAoit[ID_ALPHA]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT alpha color shader resource view");
    }

    hr = device->CreateShaderResourceView(m_pAoitNodeCountTexture, nullptr, &m_srvPtrAoit[ID_NODE_COUNT]);
    assert(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        throw std::runtime_error("Failed to create AOIT node count shader resource view");
    }
}

void AoitRenderService::ReleaseAoitResource()
{
    safeRelease(m_pAoitDepthTexture);
    safeRelease(m_pAoitRedColorTexture);
    safeRelease(m_pAoitGreenColorTexture);
    safeRelease(m_pAoitBlueColorTexture);
    safeRelease(m_pAoitAlphaColorTexture);
    safeRelease(m_pAoitNodeCountTexture);
    
    for (auto& it : m_uavPtrAoit)
    {
        safeRelease(it);
    }

    for (auto& it : m_srvPtrAoit)
    {
        safeRelease(it);
    }
}

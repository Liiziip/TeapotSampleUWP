#include "pch.h"
#include "Sample3DSceneRenderer.h"

#include "..\Common\DirectXHelper.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ppltasks.h>

using namespace D3D_Teapot;
using namespace DirectX;
using namespace Microsoft::WRL;
using namespace Windows::Foundation;
using namespace concurrency;

namespace
{
    const D3D11_INPUT_ELEMENT_DESC kTeapotInputElements[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    // The skybox shader does not need NORMAL, but the buffer still contains it
    // at bytes 12..23 because the file format is the original D3DX FVF layout.
    const D3D11_INPUT_ELEMENT_DESC kSkyboxInputElements[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    [[noreturn]] void ThrowInvalidAssets()
    {
        throw ref new Platform::FailureException();
    }

    std::uint32_t ReadU32(const std::vector<byte>& data, std::size_t& offset)
    {
        if (offset + sizeof(std::uint32_t) > data.size())
        {
            ThrowInvalidAssets();
        }
        std::uint32_t value = 0;
        std::memcpy(&value, data.data() + offset, sizeof(value));
        offset += sizeof(value);
        return value;
    }
}

Sample3DSceneRenderer::Sample3DSceneRenderer(const std::shared_ptr<DX::DeviceResources>& deviceResources) :
    m_deviceResources(deviceResources),
    m_world(XMMatrixIdentity()),
    m_view(XMMatrixTranslation(0.0f, 0.0f, 3.0f)),
    m_projection(XMMatrixIdentity()),
    m_dragBase(XMMatrixIdentity()),
    m_planeWorld(XMMatrixIdentity())
{
    CreateDeviceDependentResources();
    CreateWindowSizeDependentResources();
}

void Sample3DSceneRenderer::CreateDeviceDependentResources()
{
    m_loadingComplete = false;

    auto device = m_deviceResources->GetD3DDevice();

    D3D11_SAMPLER_DESC samplerDesc = {};
    samplerDesc.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    samplerDesc.MinLOD = 0;
    samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
    DX::ThrowIfFailed(device->CreateSamplerState(&samplerDesc, &m_sampler));

    CreateCubeMapResources();
    CreateSphereMapResources();

    auto loadVertexShader = DX::ReadDataAsync(L"SphereMapVertexShader.cso");
    auto loadPixelShader = DX::ReadDataAsync(L"SphereMapPixelShader.cso");
    auto loadSkyboxVertexShader = DX::ReadDataAsync(L"SkyboxVertexShader.cso");
    auto loadSkyboxPixelShader = DX::ReadDataAsync(L"SkyboxPixelShader.cso");
    auto loadCubeVertexShader = DX::ReadDataAsync(L"CubeMapVertexShader.cso");
    auto loadCubePixelShader = DX::ReadDataAsync(L"CubeMapPixelShader.cso");
    auto loadSphereEncodeVertexShader = DX::ReadDataAsync(L"SphereMapEncodeVertexShader.cso");
    auto loadSphereEncodePixelShader = DX::ReadDataAsync(L"SphereMapEncodePixelShader.cso");
    // Packaged as Content\SphereMapAssets.bin (see the None/DeploymentContent
    // item in D3D_Teapot.vcxproj), so read it from that relative path.
    auto loadAssets = DX::ReadDataAsync(L"Content\\SphereMapAssets.bin");

    auto createVertexShaderTask = loadVertexShader.then(
        [this, device](const std::vector<byte>& fileData)
        {
            DX::ThrowIfFailed(device->CreateVertexShader(
                fileData.data(), fileData.size(), nullptr, &m_vertexShader));
            DX::ThrowIfFailed(device->CreateInputLayout(
                kTeapotInputElements,
                ARRAYSIZE(kTeapotInputElements),
                fileData.data(),
                fileData.size(),
                &m_inputLayout));
        });

    auto createPixelShaderTask = loadPixelShader.then(
        [this, device](const std::vector<byte>& fileData)
        {
            DX::ThrowIfFailed(device->CreatePixelShader(
                fileData.data(), fileData.size(), nullptr, &m_pixelShader));

            CD3D11_BUFFER_DESC constantBufferDesc(
                sizeof(SphereMapConstantBuffer), D3D11_BIND_CONSTANT_BUFFER);
            DX::ThrowIfFailed(device->CreateBuffer(
                &constantBufferDesc, nullptr, &m_constantBuffer));
        });

    auto createSkyboxVertexShaderTask = loadSkyboxVertexShader.then(
        [this, device](const std::vector<byte>& fileData)
        {
            DX::ThrowIfFailed(device->CreateVertexShader(
                fileData.data(), fileData.size(), nullptr, &m_skyboxVertexShader));
            DX::ThrowIfFailed(device->CreateInputLayout(
                kSkyboxInputElements,
                ARRAYSIZE(kSkyboxInputElements),
                fileData.data(),
                fileData.size(),
                &m_skyboxInputLayout));
        });

    auto createSkyboxPixelShaderTask = loadSkyboxPixelShader.then(
        [this, device](const std::vector<byte>& fileData)
        {
            DX::ThrowIfFailed(device->CreatePixelShader(
                fileData.data(), fileData.size(), nullptr, &m_skyboxPixelShader));

            CD3D11_BUFFER_DESC constantBufferDesc(
                sizeof(SkyboxConstantBuffer), D3D11_BIND_CONSTANT_BUFFER);
            DX::ThrowIfFailed(device->CreateBuffer(
                &constantBufferDesc, nullptr, &m_skyboxConstantBuffer));
        });

    auto createCubeVertexShaderTask = loadCubeVertexShader.then(
        [this, device](const std::vector<byte>& fileData)
        {
            DX::ThrowIfFailed(device->CreateVertexShader(
                fileData.data(), fileData.size(), nullptr, &m_cubeVertexShader));
            DX::ThrowIfFailed(device->CreateInputLayout(
                kTeapotInputElements,
                ARRAYSIZE(kTeapotInputElements),
                fileData.data(),
                fileData.size(),
                &m_cubeInputLayout));
        });

    auto createCubePixelShaderTask = loadCubePixelShader.then(
        [this, device](const std::vector<byte>& fileData)
        {
            DX::ThrowIfFailed(device->CreatePixelShader(
                fileData.data(), fileData.size(), nullptr, &m_cubePixelShader));

            CD3D11_BUFFER_DESC constantBufferDesc(
                sizeof(CubeMapConstantBuffer), D3D11_BIND_CONSTANT_BUFFER);
            DX::ThrowIfFailed(device->CreateBuffer(
                &constantBufferDesc, nullptr, &m_cubeConstantBuffer));
        });

    auto createSphereEncodeVertexShaderTask = loadSphereEncodeVertexShader.then(
        [this, device](const std::vector<byte>& fileData)
        {
            DX::ThrowIfFailed(device->CreateVertexShader(
                fileData.data(), fileData.size(), nullptr, &m_sphereEncodeVertexShader));
        });

    auto createSphereEncodePixelShaderTask = loadSphereEncodePixelShader.then(
        [this, device](const std::vector<byte>& fileData)
        {
            DX::ThrowIfFailed(device->CreatePixelShader(
                fileData.data(), fileData.size(), nullptr, &m_sphereEncodePixelShader));
        });

    auto createMeshesTask = loadAssets.then(
        [this](const std::vector<byte>& fileData)
        {
            LoadAssets(fileData);
        });

    auto allTasks = createVertexShaderTask &&
                    createPixelShaderTask &&
                    createSkyboxVertexShaderTask &&
                    createSkyboxPixelShaderTask &&
                    createCubeVertexShaderTask &&
                    createCubePixelShaderTask &&
                    createSphereEncodeVertexShaderTask &&
                    createSphereEncodePixelShaderTask &&
                    createMeshesTask;

    allTasks.then([this]()
    {
        m_loadingComplete = true;
    });
}

void Sample3DSceneRenderer::CreateCubeMapResources()
{
    auto device = m_deviceResources->GetD3DDevice();
    constexpr UINT kCubeSize = 256;

    // Dynamic 256x256 cube map; CubeMap.exe used D3DXCreateRenderToEnvMap
    // with a 256 texel face, one mip level and a D16 depth buffer.
    D3D11_TEXTURE2D_DESC cubeDesc = {};
    cubeDesc.Width = kCubeSize;
    cubeDesc.Height = kCubeSize;
    cubeDesc.MipLevels = 1;
    cubeDesc.ArraySize = 6;
    cubeDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    cubeDesc.SampleDesc.Count = 1;
    cubeDesc.Usage = D3D11_USAGE_DEFAULT;
    cubeDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    cubeDesc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;
    DX::ThrowIfFailed(device->CreateTexture2D(
        &cubeDesc, nullptr, &m_cubeMapTexture));

    D3D11_SHADER_RESOURCE_VIEW_DESC cubeViewDesc = {};
    cubeViewDesc.Format = cubeDesc.Format;
    cubeViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
    cubeViewDesc.TextureCube.MostDetailedMip = 0;
    cubeViewDesc.TextureCube.MipLevels = 1;
    DX::ThrowIfFailed(device->CreateShaderResourceView(
        m_cubeMapTexture.Get(), &cubeViewDesc, &m_cubeMapView));

    D3D11_RENDER_TARGET_VIEW_DESC faceViewDesc = {};
    faceViewDesc.Format = cubeDesc.Format;
    faceViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
    faceViewDesc.Texture2DArray.MipSlice = 0;
    faceViewDesc.Texture2DArray.ArraySize = 1;
    for (UINT face = 0; face < 6; ++face)
    {
        faceViewDesc.Texture2DArray.FirstArraySlice = face;
        DX::ThrowIfFailed(device->CreateRenderTargetView(
            m_cubeMapTexture.Get(), &faceViewDesc, &m_cubeMapFaceViews[face]));
    }

    D3D11_TEXTURE2D_DESC depthDesc = {};
    depthDesc.Width = kCubeSize;
    depthDesc.Height = kCubeSize;
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.Usage = D3D11_USAGE_DEFAULT;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    DX::ThrowIfFailed(device->CreateTexture2D(
        &depthDesc, nullptr, &m_cubeDepthTexture));

    D3D11_DEPTH_STENCIL_VIEW_DESC depthViewDesc = {};
    depthViewDesc.Format = depthDesc.Format;
    depthViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    DX::ThrowIfFailed(device->CreateDepthStencilView(
        m_cubeDepthTexture.Get(), &depthViewDesc, &m_cubeDepthView));

    D3D11_SAMPLER_DESC clampDesc = {};
    clampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    clampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    clampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    clampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    clampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    clampDesc.MinLOD = 0;
    clampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    DX::ThrowIfFailed(device->CreateSamplerState(&clampDesc, &m_cubeSampler));

    // CubeMap.exe used D3DRS_ZFUNC = ALWAYS for the skybox pass and
    // LESSEQUAL for the airplane and teapot passes.
    D3D11_DEPTH_STENCIL_DESC depthStateDesc = {};
    depthStateDesc.DepthEnable = TRUE;
    depthStateDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    depthStateDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    depthStateDesc.StencilEnable = FALSE;
    DX::ThrowIfFailed(device->CreateDepthStencilState(
        &depthStateDesc, &m_depthAlways));
    depthStateDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    DX::ThrowIfFailed(device->CreateDepthStencilState(
        &depthStateDesc, &m_depthLessEqual));

    // 1x1 opaque white replacement for the two untectured airplane subsets.
    const std::uint32_t whitePixel = 0xFFFFFFFFu;
    D3D11_TEXTURE2D_DESC whiteDesc = {};
    whiteDesc.Width = 1;
    whiteDesc.Height = 1;
    whiteDesc.MipLevels = 1;
    whiteDesc.ArraySize = 1;
    whiteDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    whiteDesc.SampleDesc.Count = 1;
    whiteDesc.Usage = D3D11_USAGE_IMMUTABLE;
    whiteDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA whiteInit = {};
    whiteInit.pSysMem = &whitePixel;
    whiteInit.SysMemPitch = sizeof(whitePixel);
    ComPtr<ID3D11Texture2D> whiteTexture;
    DX::ThrowIfFailed(device->CreateTexture2D(
        &whiteDesc, &whiteInit, &whiteTexture));
    DX::ThrowIfFailed(device->CreateShaderResourceView(
        whiteTexture.Get(), nullptr, &m_whiteTexture));
}

void Sample3DSceneRenderer::CreateSphereMapResources()
{
    auto device = m_deviceResources->GetD3DDevice();
    constexpr UINT kEnvCubeSize = 512;
    constexpr UINT kSphereMapSize = 1024;

    // SphereMap mode now uses the same kind of dynamic, view-oriented
    // environment as CubeMap.exe's Sphere fallback, but at higher resolution:
    // a 512x512x6 skybox-only cube is encoded into a 1024x1024 RGBA8 sphere map
    // every frame.
    D3D11_TEXTURE2D_DESC cubeDesc = {};
    cubeDesc.Width = kEnvCubeSize;
    cubeDesc.Height = kEnvCubeSize;
    cubeDesc.MipLevels = 1;
    cubeDesc.ArraySize = 6;
    cubeDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    cubeDesc.SampleDesc.Count = 1;
    cubeDesc.Usage = D3D11_USAGE_DEFAULT;
    cubeDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    cubeDesc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;
    DX::ThrowIfFailed(device->CreateTexture2D(
        &cubeDesc, nullptr, &m_envCubeTexture));

    D3D11_SHADER_RESOURCE_VIEW_DESC cubeViewDesc = {};
    cubeViewDesc.Format = cubeDesc.Format;
    cubeViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
    cubeViewDesc.TextureCube.MostDetailedMip = 0;
    cubeViewDesc.TextureCube.MipLevels = 1;
    DX::ThrowIfFailed(device->CreateShaderResourceView(
        m_envCubeTexture.Get(), &cubeViewDesc, &m_envCubeView));

    D3D11_RENDER_TARGET_VIEW_DESC faceViewDesc = {};
    faceViewDesc.Format = cubeDesc.Format;
    faceViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
    faceViewDesc.Texture2DArray.MipSlice = 0;
    faceViewDesc.Texture2DArray.ArraySize = 1;
    for (UINT face = 0; face < 6; ++face)
    {
        faceViewDesc.Texture2DArray.FirstArraySlice = face;
        DX::ThrowIfFailed(device->CreateRenderTargetView(
            m_envCubeTexture.Get(), &faceViewDesc, &m_envCubeFaceViews[face]));
    }

    D3D11_TEXTURE2D_DESC depthDesc = {};
    depthDesc.Width = kEnvCubeSize;
    depthDesc.Height = kEnvCubeSize;
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.Usage = D3D11_USAGE_DEFAULT;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    DX::ThrowIfFailed(device->CreateTexture2D(
        &depthDesc, nullptr, &m_envCubeDepthTexture));

    D3D11_DEPTH_STENCIL_VIEW_DESC depthViewDesc = {};
    depthViewDesc.Format = depthDesc.Format;
    depthViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    DX::ThrowIfFailed(device->CreateDepthStencilView(
        m_envCubeDepthTexture.Get(), &depthViewDesc, &m_envCubeDepthView));

    D3D11_TEXTURE2D_DESC sphereDesc = {};
    sphereDesc.Width = kSphereMapSize;
    sphereDesc.Height = kSphereMapSize;
    sphereDesc.MipLevels = 1;
    sphereDesc.ArraySize = 1;
    sphereDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sphereDesc.SampleDesc.Count = 1;
    sphereDesc.Usage = D3D11_USAGE_DEFAULT;
    sphereDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    DX::ThrowIfFailed(device->CreateTexture2D(
        &sphereDesc, nullptr, &m_sphereMapTarget));

    D3D11_RENDER_TARGET_VIEW_DESC sphereRtvDesc = {};
    sphereRtvDesc.Format = sphereDesc.Format;
    sphereRtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    DX::ThrowIfFailed(device->CreateRenderTargetView(
        m_sphereMapTarget.Get(), &sphereRtvDesc, &m_sphereMapRTV));

    D3D11_SHADER_RESOURCE_VIEW_DESC sphereSrvDesc = {};
    sphereSrvDesc.Format = sphereDesc.Format;
    sphereSrvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sphereSrvDesc.Texture2D.MostDetailedMip = 0;
    sphereSrvDesc.Texture2D.MipLevels = 1;
    DX::ThrowIfFailed(device->CreateShaderResourceView(
        m_sphereMapTarget.Get(), &sphereSrvDesc, &m_sphereMapTexture));

    // Three NDC vertices for a fullscreen triangle. Position is already in
    // clip space; UV spans (0,0)-(2,2). The skybox input layout consumes only
    // POSITION and TEXCOORD0, so vertices use the same 32-byte SkyboxVertex
    // layout as the visible skybox (the normal field is unused here).
    static const SkyboxVertex kFullscreenTriangle[3] =
    {
        { { -1.0f,  1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f } },
        { {  3.0f,  1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 2.0f, 0.0f } },
        { { -1.0f, -3.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 2.0f } },
    };
    D3D11_BUFFER_DESC encodeVbDesc = {};
    encodeVbDesc.ByteWidth = sizeof(kFullscreenTriangle);
    encodeVbDesc.Usage = D3D11_USAGE_IMMUTABLE;
    encodeVbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA encodeVbData = {};
    encodeVbData.pSysMem = kFullscreenTriangle;
    DX::ThrowIfFailed(device->CreateBuffer(
        &encodeVbDesc, &encodeVbData, &m_encodeVertexBuffer));
}

void Sample3DSceneRenderer::LoadAssets(const std::vector<byte>& data)
{
    // The file is produced by CubeMap_RE\tools\export_combined_assets.py from
    // the meshes and textures returned by the original D3DXLoadMeshFromX calls.
    const std::size_t fixedHeaderSize = 268;
    if (data.size() < fixedHeaderSize ||
        std::memcmp(data.data(), "SPHMAP20", 8) != 0)
    {
        ThrowInvalidAssets();
    }

    std::size_t offset = 8;
    const std::uint32_t version = ReadU32(data, offset);
    const std::uint32_t teapotVertexCount = ReadU32(data, offset);
    const std::uint32_t teapotIndexCount = ReadU32(data, offset);
    const std::uint32_t teapotIndexIs32 = ReadU32(data, offset);
    const std::uint32_t skyboxMaterialCount = ReadU32(data, offset);
    const std::uint32_t skyboxVertexCount = ReadU32(data, offset);
    const std::uint32_t skyboxIndexCount = ReadU32(data, offset);
    const std::uint32_t skyboxFaceCount = ReadU32(data, offset);
    const std::uint32_t reserved = ReadU32(data, offset);
    const std::uint32_t sphereWidth = ReadU32(data, offset);
    const std::uint32_t sphereHeight = ReadU32(data, offset);
    const std::uint32_t sphereFormat = ReadU32(data, offset);

    std::array<std::uint32_t, 6> skyboxWidths = {};
    std::array<std::uint32_t, 6> skyboxHeights = {};
    std::array<std::uint32_t, 6> skyboxFormats = {};
    for (int i = 0; i < 6; ++i)
    {
        skyboxWidths[i] = ReadU32(data, offset);
        skyboxHeights[i] = ReadU32(data, offset);
        skyboxFormats[i] = ReadU32(data, offset);
    }

    // Combined v2 extension: CubeMap airplane geometry, material subsets and
    // textures (bihull.bmp, wings.bmp).
    const std::uint32_t airplaneVertexCount = ReadU32(data, offset);
    const std::uint32_t airplaneIndexCount = ReadU32(data, offset);
    const std::uint32_t airplaneMaterialCount = ReadU32(data, offset);
    const std::uint32_t airplaneIndexIs32 = ReadU32(data, offset);
    const std::uint32_t airplaneTextureCount = ReadU32(data, offset);
    if (airplaneMaterialCount != 8 || airplaneTextureCount != 2)
    {
        ThrowInvalidAssets();
    }
    std::array<std::uint32_t, 2> airplaneTextureWidths = {};
    std::array<std::uint32_t, 2> airplaneTextureHeights = {};
    std::array<std::uint32_t, 2> airplaneTextureFormats = {};
    for (int i = 0; i < 2; ++i)
    {
        airplaneTextureWidths[i] = ReadU32(data, offset);
        airplaneTextureHeights[i] = ReadU32(data, offset);
        airplaneTextureFormats[i] = ReadU32(data, offset);
    }

    std::vector<AirplaneSubset> airplaneSubsets;
    airplaneSubsets.reserve(airplaneMaterialCount);
    for (std::uint32_t i = 0; i < airplaneMaterialCount; ++i)
    {
        AirplaneSubset subset = {};
        subset.startIndex = ReadU32(data, offset);
        subset.indexCount = ReadU32(data, offset);
        subset.textureIndex = ReadU32(data, offset);
        airplaneSubsets.push_back(subset);
    }

    if (offset != fixedHeaderSize ||
        version != 2 ||
        teapotIndexIs32 != 0 ||
        skyboxMaterialCount != 6 ||
        skyboxFaceCount != 6 ||
        skyboxIndexCount != skyboxFaceCount * 6 ||
        reserved != 0 ||
        sphereFormat != 1 ||
        airplaneIndexIs32 != 0 ||
        teapotVertexCount == 0 ||
        teapotIndexCount == 0 ||
        skyboxVertexCount == 0 ||
        sphereWidth == 0 ||
        sphereHeight == 0 ||
        airplaneVertexCount == 0 ||
        airplaneIndexCount == 0 ||
        airplaneIndexCount % 3 != 0)
    {
        ThrowInvalidAssets();
    }
    for (int i = 0; i < 6; ++i)
    {
        if (skyboxFormats[i] != 1 || skyboxWidths[i] == 0 || skyboxHeights[i] == 0)
        {
            ThrowInvalidAssets();
        }
    }
    for (int i = 0; i < 2; ++i)
    {
        if (airplaneTextureFormats[i] != 1 ||
            airplaneTextureWidths[i] == 0 ||
            airplaneTextureHeights[i] == 0)
        {
            ThrowInvalidAssets();
        }
    }

    std::uint32_t coveredAirplaneIndices = 0;
    for (const AirplaneSubset& subset : airplaneSubsets)
    {
        if (subset.indexCount == 0 ||
            subset.indexCount % 3 != 0 ||
            subset.indexCount > airplaneIndexCount ||
            subset.startIndex > airplaneIndexCount - subset.indexCount ||
            (subset.textureIndex != 0 &&
             subset.textureIndex != 1 &&
             subset.textureIndex != 0xFFFFFFFFu))
        {
            ThrowInvalidAssets();
        }
        coveredAirplaneIndices += subset.indexCount;
    }
    if (coveredAirplaneIndices != airplaneIndexCount)
    {
        ThrowInvalidAssets();
    }

    const std::size_t teapotVertexBytes =
        static_cast<std::size_t>(teapotVertexCount) * sizeof(TeapotVertex);
    const std::size_t teapotIndexBytes =
        static_cast<std::size_t>(teapotIndexCount) * sizeof(std::uint16_t);
    const std::size_t skyboxVertexBytes =
        static_cast<std::size_t>(skyboxVertexCount) * sizeof(SkyboxVertex);
    const std::size_t skyboxIndexBytes =
        static_cast<std::size_t>(skyboxIndexCount) * sizeof(std::uint16_t);
    const std::size_t airplaneVertexBytes =
        static_cast<std::size_t>(airplaneVertexCount) * sizeof(SkyboxVertex);
    const std::size_t airplaneIndexBytes =
        static_cast<std::size_t>(airplaneIndexCount) * sizeof(std::uint16_t);
    const std::size_t sphereBytes =
        static_cast<std::size_t>(sphereWidth) * sphereHeight * 4;
    std::size_t skyboxImageBytes = 0;
    for (int i = 0; i < 6; ++i)
    {
        skyboxImageBytes +=
            static_cast<std::size_t>(skyboxWidths[i]) * skyboxHeights[i] * 4;
    }
    std::size_t airplaneImageBytes = 0;
    for (int i = 0; i < 2; ++i)
    {
        airplaneImageBytes +=
            static_cast<std::size_t>(airplaneTextureWidths[i]) *
            airplaneTextureHeights[i] * 4;
    }

    const std::size_t expectedSize = offset + teapotVertexBytes +
        teapotIndexBytes + skyboxVertexBytes + skyboxIndexBytes +
        airplaneVertexBytes + airplaneIndexBytes +
        sphereBytes + skyboxImageBytes + airplaneImageBytes;
    if (data.size() != expectedSize)
    {
        ThrowInvalidAssets();
    }

    const byte* cursor = data.data() + offset;
    const byte* const teapotVertexData = cursor;
    cursor += teapotVertexBytes;
    const byte* const teapotIndexData = cursor;
    cursor += teapotIndexBytes;
    const byte* const skyboxVertexData = cursor;
    cursor += skyboxVertexBytes;
    const byte* const skyboxIndexData = cursor;
    cursor += skyboxIndexBytes;
    const byte* const airplaneVertexData = cursor;
    cursor += airplaneVertexBytes;
    const byte* const airplaneIndexData = cursor;
    cursor += airplaneIndexBytes;
    cursor += sphereBytes;
    const byte* skyboxImageData = cursor;
    cursor += skyboxImageBytes;
    const byte* airplaneImageData = cursor;

    auto device = m_deviceResources->GetD3DDevice();

    {
        D3D11_SUBRESOURCE_DATA initData = {};
        initData.pSysMem = teapotVertexData;
        CD3D11_BUFFER_DESC desc(static_cast<UINT>(teapotVertexBytes), D3D11_BIND_VERTEX_BUFFER);
        DX::ThrowIfFailed(device->CreateBuffer(&desc, &initData, &m_teapotVertexBuffer));

        initData = {};
        initData.pSysMem = teapotIndexData;
        CD3D11_BUFFER_DESC indexDesc(static_cast<UINT>(teapotIndexBytes), D3D11_BIND_INDEX_BUFFER);
        DX::ThrowIfFailed(device->CreateBuffer(&indexDesc, &initData, &m_teapotIndexBuffer));
    }

    {
        D3D11_SUBRESOURCE_DATA initData = {};
        initData.pSysMem = skyboxVertexData;
        CD3D11_BUFFER_DESC desc(static_cast<UINT>(skyboxVertexBytes), D3D11_BIND_VERTEX_BUFFER);
        DX::ThrowIfFailed(device->CreateBuffer(&desc, &initData, &m_skyboxVertexBuffer));

        initData = {};
        initData.pSysMem = skyboxIndexData;
        CD3D11_BUFFER_DESC indexDesc(static_cast<UINT>(skyboxIndexBytes), D3D11_BIND_INDEX_BUFFER);
        DX::ThrowIfFailed(device->CreateBuffer(&indexDesc, &initData, &m_skyboxIndexBuffer));
    }

    {
        D3D11_SUBRESOURCE_DATA initData = {};
        initData.pSysMem = airplaneVertexData;
        CD3D11_BUFFER_DESC desc(static_cast<UINT>(airplaneVertexBytes), D3D11_BIND_VERTEX_BUFFER);
        DX::ThrowIfFailed(device->CreateBuffer(&desc, &initData, &m_airplaneVertexBuffer));

        initData = {};
        initData.pSysMem = airplaneIndexData;
        CD3D11_BUFFER_DESC indexDesc(static_cast<UINT>(airplaneIndexBytes), D3D11_BIND_INDEX_BUFFER);
        DX::ThrowIfFailed(device->CreateBuffer(&indexDesc, &initData, &m_airplaneIndexBuffer));
    }

    auto createTexture = [device](const byte* pixels, UINT width, UINT height)
    {
        D3D11_TEXTURE2D_DESC textureDesc = {};
        textureDesc.Width = width;
        textureDesc.Height = height;
        textureDesc.MipLevels = 1;
        textureDesc.ArraySize = 1;
        textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        textureDesc.SampleDesc.Count = 1;
        textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
        textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA initData = {};
        initData.pSysMem = pixels;
        initData.SysMemPitch = width * 4;

        ComPtr<ID3D11Texture2D> texture;
        DX::ThrowIfFailed(device->CreateTexture2D(&textureDesc, &initData, &texture));

        ComPtr<ID3D11ShaderResourceView> view;
        DX::ThrowIfFailed(device->CreateShaderResourceView(texture.Get(), nullptr, &view));
        return view;
    };

    for (int i = 0; i < 6; ++i)
    {
        m_skyboxTextures[i] = createTexture(skyboxImageData, skyboxWidths[i], skyboxHeights[i]);
        skyboxImageData += static_cast<std::size_t>(skyboxWidths[i]) * skyboxHeights[i] * 4;
    }

    for (int i = 0; i < 2; ++i)
    {
        m_airplaneTextures[i] = createTexture(
            airplaneImageData,
            airplaneTextureWidths[i],
            airplaneTextureHeights[i]);
        airplaneImageData += static_cast<std::size_t>(airplaneTextureWidths[i]) *
            airplaneTextureHeights[i] * 4;
    }

    m_teapotIndexCount = teapotIndexCount;
    m_skyboxIndexCount = skyboxIndexCount;
    m_skyboxFaceCount = skyboxFaceCount;
    m_airplaneIndexCount = airplaneIndexCount;
    m_airplaneSubsets = airplaneSubsets;
}

void Sample3DSceneRenderer::CreateWindowSizeDependentResources()
{
    const Size outputSize = m_deviceResources->GetOutputSize();

    // The original sample uses a fixed vertical field of view of 1.2566371
    // radians (72 degrees), aspect = width / height, zNear = 0.5, zFar = 100.
    const float aspectRatio = (outputSize.Height > 0.0f)
        ? outputSize.Width / outputSize.Height
        : 1.0f;
    const float fovAngleY = 1.2566370614359172f;
    m_projection = XMMatrixPerspectiveFovLH(fovAngleY, aspectRatio, 0.5f, 100.0f);

    // The swap chain follows the display rotation. Apply the matching
    // post-projection screen rotation so the 3D scene turns with the
    // device (the D2D HUD already uses GetOrientationTransform2D).
    const XMFLOAT4X4 orientation3D = m_deviceResources->GetOrientationTransform3D();
    m_projection = XMMatrixMultiply(m_projection, XMLoadFloat4x4(&orientation3D));
}

void Sample3DSceneRenderer::ReleaseDeviceDependentResources()
{
    m_loadingComplete = false;

    m_teapotVertexBuffer.Reset();
    m_teapotIndexBuffer.Reset();
    m_skyboxVertexBuffer.Reset();
    m_skyboxIndexBuffer.Reset();
    for (auto& texture : m_skyboxTextures)
    {
        texture.Reset();
    }
    m_sphereMapTexture.Reset();
    m_sampler.Reset();

    m_sphereEncodeVertexShader.Reset();
    m_sphereEncodePixelShader.Reset();
    m_envCubeTexture.Reset();
    m_envCubeView.Reset();
    for (auto& view : m_envCubeFaceViews)
    {
        view.Reset();
    }
    m_envCubeDepthTexture.Reset();
    m_envCubeDepthView.Reset();
    m_sphereMapTarget.Reset();
    m_sphereMapRTV.Reset();
    m_encodeVertexBuffer.Reset();

    m_inputLayout.Reset();
    m_vertexShader.Reset();
    m_pixelShader.Reset();
    m_constantBuffer.Reset();
    m_skyboxInputLayout.Reset();
    m_skyboxVertexShader.Reset();
    m_skyboxPixelShader.Reset();
    m_skyboxConstantBuffer.Reset();

    m_airplaneVertexBuffer.Reset();
    m_airplaneIndexBuffer.Reset();
    m_airplaneSubsets.clear();
    m_airplaneIndexCount = 0;
    for (auto& texture : m_airplaneTextures)
    {
        texture.Reset();
    }
    m_whiteTexture.Reset();

    m_cubeInputLayout.Reset();
    m_cubeVertexShader.Reset();
    m_cubePixelShader.Reset();
    m_cubeConstantBuffer.Reset();
    m_cubeMapView.Reset();
    m_cubeMapTexture.Reset();
    for (auto& view : m_cubeMapFaceViews)
    {
        view.Reset();
    }
    m_cubeDepthTexture.Reset();
    m_cubeDepthView.Reset();
    m_cubeSampler.Reset();
    m_depthAlways.Reset();
    m_depthLessEqual.Reset();
}

void Sample3DSceneRenderer::Update(DX::StepTimer const& timer)
{
    if (!m_loadingComplete)
    {
        return;
    }

    if (m_tracking)
    {
        // CSphereMapApp::FrameMove: while the left button is held,
        //   m_matView = m_dragBase * Rotation(mouse) * Translation(0, 0, 3)
        // The object does not auto-rotate during a drag.
        const XMMATRIX pointer = PointerRotation(m_pointerX, m_pointerY);
        m_view = XMMatrixMultiply(
            XMMatrixMultiply(m_dragBase, pointer),
            XMMatrixTranslation(0.0f, 0.0f, 3.0f));
    }
    else if (!m_cubeMapMode)
    {
        // CSphereMapApp::FrameMove: m_matWorld *= RotationY(-elapsedSeconds).
        // One full revolution takes 2*pi seconds.
        const float elapsed = static_cast<float>(timer.GetElapsedSeconds());
        m_world = XMMatrixMultiply(m_world, XMMatrixRotationY(-elapsed));
    }

    if (m_cubeMapMode)
    {
        // CubeMap.exe::FrameMove:
        //   m_planeWorld = Scale(0.2) * Translation(0, 2, 0)
        //                * RotationX(totalTime * -2.9)
        //                * RotationY(totalTime * 1.055)
        // The teapot's world matrix (+0x3c0) is never touched in CubeMap.exe,
        // so it stays still while this mode is active.
        const float totalSeconds = static_cast<float>(timer.GetTotalSeconds());
        XMMATRIX plane = XMMatrixScaling(0.2f, 0.2f, 0.2f);
        plane = XMMatrixMultiply(plane, XMMatrixTranslation(0.0f, 2.0f, 0.0f));
        plane = XMMatrixMultiply(plane, XMMatrixRotationX(totalSeconds * -2.9f));
        plane = XMMatrixMultiply(plane, XMMatrixRotationY(totalSeconds * 1.055f));
        m_planeWorld = plane;
    }
}

void Sample3DSceneRenderer::SetCubeMapMode(bool enabled)
{
    m_cubeMapMode = enabled;
}

void Sample3DSceneRenderer::DrawSkybox(
    const XMMATRIX& view, const XMMATRIX& projection, bool clampCoordinates)
{
    auto context = m_deviceResources->GetD3DDeviceContext();

    // CubeMap.exe (and SphereMap.exe) draw the skybox with ZFUNC = ALWAYS.
    context->OMSetDepthStencilState(m_depthAlways.Get(), 0);

    XMMATRIX skyboxView = view;
    skyboxView.r[3] = XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
    const XMMATRIX skyboxWorldViewProj = XMMatrixMultiply(
        XMMatrixMultiply(XMMatrixScaling(10.0f, 10.0f, 10.0f), skyboxView),
        projection);
    XMStoreFloat4x4(
        &m_skyboxConstantBufferData.worldViewProj,
        XMMatrixTranspose(skyboxWorldViewProj));

    context->UpdateSubresource1(
        m_skyboxConstantBuffer.Get(), 0, nullptr,
        &m_skyboxConstantBufferData, 0, 0, 0);

    UINT skyboxStride = sizeof(SkyboxVertex);
    UINT skyboxOffset = 0;
    context->IASetVertexBuffers(
        0, 1, m_skyboxVertexBuffer.GetAddressOf(), &skyboxStride, &skyboxOffset);
    context->IASetIndexBuffer(m_skyboxIndexBuffer.Get(), DXGI_FORMAT_R16_UINT, 0);
    context->IASetInputLayout(m_skyboxInputLayout.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(m_skyboxVertexShader.Get(), nullptr, 0);
    ID3D11Buffer* skyboxConstantBuffer = m_skyboxConstantBuffer.Get();
    context->VSSetConstantBuffers1(0, 1, &skyboxConstantBuffer, nullptr, nullptr);
    context->PSSetShader(m_skyboxPixelShader.Get(), nullptr, 0);
    // CubeMap.exe's Cube technique clamps texture coordinates, and so does
    // the dynamic environment capture used by Sphere mode; only the visible
    // SphereMap skybox pass uses the original wrapped sampler.
    ID3D11SamplerState* sampler =
        clampCoordinates ? m_cubeSampler.Get() : m_sampler.Get();
    context->PSSetSamplers(0, 1, &sampler);

    for (UINT face = 0; face < m_skyboxFaceCount; ++face)
    {
        ID3D11ShaderResourceView* texture = m_skyboxTextures[face].Get();
        context->PSSetShaderResources(0, 1, &texture);
        context->DrawIndexed(6, face * 6, 0);
    }
}

void Sample3DSceneRenderer::DrawAirplane(const XMMATRIX& view, const XMMATRIX& projection)
{
    if (!m_airplaneVertexBuffer || m_airplaneSubsets.empty())
    {
        return;
    }

    auto context = m_deviceResources->GetD3DDeviceContext();

    // CubeMap.exe draws the airplane after the skybox with ZFUNC = LESSEQUAL.
    context->OMSetDepthStencilState(m_depthLessEqual.Get(), 0);

    const XMMATRIX worldViewProj = XMMatrixMultiply(
        XMMatrixMultiply(m_planeWorld, view), projection);
    XMStoreFloat4x4(
        &m_skyboxConstantBufferData.worldViewProj,
        XMMatrixTranspose(worldViewProj));
    context->UpdateSubresource1(
        m_skyboxConstantBuffer.Get(), 0, nullptr,
        &m_skyboxConstantBufferData, 0, 0, 0);

    UINT stride = sizeof(SkyboxVertex);
    UINT bufferOffset = 0;
    context->IASetVertexBuffers(
        0, 1, m_airplaneVertexBuffer.GetAddressOf(), &stride, &bufferOffset);
    context->IASetIndexBuffer(m_airplaneIndexBuffer.Get(), DXGI_FORMAT_R16_UINT, 0);
    context->IASetInputLayout(m_skyboxInputLayout.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(m_skyboxVertexShader.Get(), nullptr, 0);
    ID3D11Buffer* skyboxConstantBuffer = m_skyboxConstantBuffer.Get();
    context->VSSetConstantBuffers1(0, 1, &skyboxConstantBuffer, nullptr, nullptr);
    context->PSSetShader(m_skyboxPixelShader.Get(), nullptr, 0);
    // The airplane's bihull/wings UVs are tiled (values outside 0..1). The
    // original CD3DFile_Mesh pass leaves the sampler in WRAP mode; clamping
    // here stretches the texture edges into large solid-colour panels.
    context->PSSetSamplers(0, 1, m_sampler.GetAddressOf());

    for (const AirplaneSubset& subset : m_airplaneSubsets)
    {
        ID3D11ShaderResourceView* texture =
            (subset.textureIndex < m_airplaneTextures.size())
            ? m_airplaneTextures[subset.textureIndex].Get()
            : m_whiteTexture.Get();
        context->PSSetShaderResources(0, 1, &texture);
        context->DrawIndexed(subset.indexCount, subset.startIndex, 0);
    }
}

void Sample3DSceneRenderer::DrawTeapot(bool cubeMode)
{
    auto context = m_deviceResources->GetD3DDeviceContext();

    // CubeMap.exe sets ZFUNC = LESSEQUAL before the teapot pass.
    context->OMSetDepthStencilState(m_depthLessEqual.Get(), 0);

    UINT teapotStride = sizeof(TeapotVertex);
    UINT teapotOffset = 0;
    context->IASetVertexBuffers(
        0, 1, m_teapotVertexBuffer.GetAddressOf(), &teapotStride, &teapotOffset);
    context->IASetIndexBuffer(m_teapotIndexBuffer.Get(), DXGI_FORMAT_R16_UINT, 0);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    if (cubeMode)
    {
        // CubeMap.exe's Cube technique: camera-space reflection vector sampled
        // from the dynamic cube map that was just generated from the skybox
        // and the airplane.
        const XMMATRIX worldView = XMMatrixMultiply(m_world, m_view);
        const XMMATRIX worldViewProj = XMMatrixMultiply(worldView, m_projection);
        XMStoreFloat4x4(
            &m_cubeConstantBufferData.worldView,
            XMMatrixTranspose(worldView));
        XMStoreFloat4x4(
            &m_cubeConstantBufferData.worldViewProj,
            XMMatrixTranspose(worldViewProj));
        context->UpdateSubresource1(
            m_cubeConstantBuffer.Get(), 0, nullptr,
            &m_cubeConstantBufferData, 0, 0, 0);

        context->IASetInputLayout(m_cubeInputLayout.Get());
        context->VSSetShader(m_cubeVertexShader.Get(), nullptr, 0);
        ID3D11Buffer* cubeConstantBuffer = m_cubeConstantBuffer.Get();
        context->VSSetConstantBuffers1(0, 1, &cubeConstantBuffer, nullptr, nullptr);
        context->PSSetShader(m_cubePixelShader.Get(), nullptr, 0);
        ID3D11ShaderResourceView* cubeMap = m_cubeMapView.Get();
        context->PSSetShaderResources(0, 1, &cubeMap);
        context->PSSetSamplers(0, 1, m_cubeSampler.GetAddressOf());
    }
    else
    {
        // SphereMap mode now uses the dynamic, view-oriented sphere map
        // captured at 1024x1024 in CaptureSphereMap(). The view-space
        // reflection math matches CubeMap.exe's dynamic Sphere fallback; at
        // the initial identity view rotation it is identical to the original
        // world-space vs_1.1 effect. The teapot still auto-rotates.
        const XMMATRIX worldView = XMMatrixMultiply(m_world, m_view);
        const XMMATRIX worldViewProj = XMMatrixMultiply(worldView, m_projection);
        XMStoreFloat4x4(
            &m_constantBufferData.worldView,
            XMMatrixTranspose(worldView));
        XMStoreFloat4x4(
            &m_constantBufferData.worldViewProj,
            XMMatrixTranspose(worldViewProj));

        context->UpdateSubresource1(
            m_constantBuffer.Get(), 0, nullptr,
            &m_constantBufferData, 0, 0, 0);

        context->IASetInputLayout(m_inputLayout.Get());
        context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
        ID3D11Buffer* teapotConstantBuffer = m_constantBuffer.Get();
        context->VSSetConstantBuffers1(0, 1, &teapotConstantBuffer, nullptr, nullptr);
        context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
        ID3D11ShaderResourceView* sphereMap = m_sphereMapTexture.Get();
        context->PSSetShaderResources(0, 1, &sphereMap);
        context->PSSetSamplers(0, 1, m_sampler.GetAddressOf());
    }

    context->DrawIndexed(m_teapotIndexCount, 0, 0);
}

void Sample3DSceneRenderer::CaptureCubeMap()
{
    auto context = m_deviceResources->GetD3DDeviceContext();

    // The original CubeMap.exe gets its environment from a 256x256 dynamic
    // render-to-environment-map, rebuilt every frame from the skybox and the
    // airplane only (a4=0 in its Render helper). The view orientation is the
    // current camera orientation with the translation zeroed; the projection
    // is 90 degrees, aspect 1, near 0.5, far 1000.
    XMMATRIX orientation = m_view;
    orientation.r[3] = XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
    const XMMATRIX cubeProjection =
        XMMatrixPerspectiveFovLH(XM_PIDIV2, 1.0f, 0.5f, 1000.0f);

    // Face order of D3DXRenderToEnvMap::Face / D3DXMatrixLookAtLH in the
    // original helper (sub_10B4120): +X, -X, +Y, -Y, +Z, -Z.
    static const XMFLOAT3 kCubeFaceAxis[6] =
    {
        { 1.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, -1.0f },
    };
    static const XMFLOAT3 kCubeFaceUp[6] =
    {
        { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, -1.0f }, { 0.0f, 0.0f, 1.0f },
        { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
    };

    D3D11_VIEWPORT previousViewport = m_deviceResources->GetScreenViewport();
    D3D11_VIEWPORT cubeViewport = {};
    cubeViewport.TopLeftX = 0.0f;
    cubeViewport.TopLeftY = 0.0f;
    cubeViewport.Width = 256.0f;
    cubeViewport.Height = 256.0f;
    cubeViewport.MinDepth = 0.0f;
    cubeViewport.MaxDepth = 1.0f;
    context->RSSetViewports(1, &cubeViewport);

    const float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    for (UINT face = 0; face < 6; ++face)
    {
        ID3D11RenderTargetView* faceView = m_cubeMapFaceViews[face].Get();
        context->OMSetRenderTargets(1, &faceView, m_cubeDepthView.Get());
        context->ClearRenderTargetView(faceView, clearColor);
        context->ClearDepthStencilView(
            m_cubeDepthView.Get(),
            D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL,
            1.0f, 0);

        const XMMATRIX faceViewMatrix = XMMatrixLookAtLH(
            XMVectorZero(),
            XMLoadFloat3(&kCubeFaceAxis[face]),
            XMLoadFloat3(&kCubeFaceUp[face]));
        const XMMATRIX view = XMMatrixMultiply(orientation, faceViewMatrix);

        DrawSkybox(view, cubeProjection, true);
        DrawAirplane(view, cubeProjection);
    }

    // Restore the main back buffer target and viewport for the visible pass.
    ID3D11RenderTargetView* const mainTarget[1] =
    {
        m_deviceResources->GetBackBufferRenderTargetView()
    };
    context->OMSetRenderTargets(
        1, mainTarget, m_deviceResources->GetDepthStencilView());
    context->RSSetViewports(1, &previousViewport);
}

void Sample3DSceneRenderer::CaptureSphereMap()
{
    auto context = m_deviceResources->GetD3DDeviceContext();

    // Sphere mode uses a high-resolution dynamic sphere map generated from
    // the same view-oriented environment the visible skybox shows. The
    // environment cube contains the skybox only (no airplane, no teapot), and
    // is encoded into the 1024x1024 RGBA8 texture every frame.
    XMMATRIX orientation = m_view;
    orientation.r[3] = XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
    const XMMATRIX cubeProjection =
        XMMatrixPerspectiveFovLH(XM_PIDIV2, 1.0f, 0.5f, 1000.0f);

    static const XMFLOAT3 kCubeFaceAxis[6] =
    {
        { 1.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, -1.0f },
    };
    static const XMFLOAT3 kCubeFaceUp[6] =
    {
        { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, -1.0f }, { 0.0f, 0.0f, 1.0f },
        { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
    };

    constexpr UINT kEnvCubeSize = 512;
    constexpr UINT kSphereMapSize = 1024;
    D3D11_VIEWPORT previousViewport = m_deviceResources->GetScreenViewport();

    D3D11_VIEWPORT cubeViewport = {};
    cubeViewport.Width = static_cast<float>(kEnvCubeSize);
    cubeViewport.Height = static_cast<float>(kEnvCubeSize);
    cubeViewport.MaxDepth = 1.0f;
    context->RSSetViewports(1, &cubeViewport);

    const float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    for (UINT face = 0; face < 6; ++face)
    {
        ID3D11RenderTargetView* faceView = m_envCubeFaceViews[face].Get();
        context->OMSetRenderTargets(1, &faceView, m_envCubeDepthView.Get());
        context->ClearRenderTargetView(faceView, clearColor);
        context->ClearDepthStencilView(
            m_envCubeDepthView.Get(),
            D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL,
            1.0f, 0);

        const XMMATRIX faceViewMatrix = XMMatrixLookAtLH(
            XMVectorZero(),
            XMLoadFloat3(&kCubeFaceAxis[face]),
            XMLoadFloat3(&kCubeFaceUp[face]));
        const XMMATRIX view = XMMatrixMultiply(orientation, faceViewMatrix);

        DrawSkybox(view, cubeProjection, true);
    }

    // Encode the environment cube into the 1024x1024 sphere map with a
    // fullscreen triangle (no vertex buffer / input layout / constant buffer).
    ID3D11RenderTargetView* sphereView = m_sphereMapRTV.Get();
    context->OMSetRenderTargets(1, &sphereView, nullptr);
    context->ClearRenderTargetView(sphereView, clearColor);

    D3D11_VIEWPORT sphereViewport = {};
    sphereViewport.Width = static_cast<float>(kSphereMapSize);
    sphereViewport.Height = static_cast<float>(kSphereMapSize);
    sphereViewport.MaxDepth = 1.0f;
    context->RSSetViewports(1, &sphereViewport);

    context->IASetInputLayout(m_skyboxInputLayout.Get());
    UINT encodeStride = sizeof(SkyboxVertex);
    UINT encodeOffset = 0;
    ID3D11Buffer* encodeVertexBuffer = m_encodeVertexBuffer.Get();
    context->IASetVertexBuffers(
        0, 1, &encodeVertexBuffer, &encodeStride, &encodeOffset);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(m_sphereEncodeVertexShader.Get(), nullptr, 0);
    context->PSSetShader(m_sphereEncodePixelShader.Get(), nullptr, 0);
    ID3D11ShaderResourceView* envCube = m_envCubeView.Get();
    context->PSSetShaderResources(0, 1, &envCube);
    context->PSSetSamplers(0, 1, m_cubeSampler.GetAddressOf());
    context->Draw(3, 0);

    // Restore the main back buffer target and viewport for the visible pass.
    ID3D11RenderTargetView* const mainTarget[1] =
    {
        m_deviceResources->GetBackBufferRenderTargetView()
    };
    context->OMSetRenderTargets(
        1, mainTarget, m_deviceResources->GetDepthStencilView());
    context->RSSetViewports(1, &previousViewport);
}

void Sample3DSceneRenderer::Render()
{
    if (!m_loadingComplete)
    {
        return;
    }

    auto context = m_deviceResources->GetD3DDeviceContext();

    if (m_cubeMapMode)
    {
        // Render the environment first, from the skybox + airplane, then use
        // it on the stationary teapot.
        CaptureCubeMap();
    }
    else
    {
        // Sphere mode: regenerate the high-resolution dynamic sphere map from
        // the view-oriented skybox environment before the visible pass.
        CaptureSphereMap();
    }

    // Skybox: World = Scale(10), View = current view without translation.
    DrawSkybox(m_view, m_projection, m_cubeMapMode);

    if (m_cubeMapMode)
    {
        // CubeMap.exe only: flying airplane in the lobby.
        DrawAirplane(m_view, m_projection);
    }

    // SphereMap.exe: rotating sphere-mapped teapot.
    // CubeMap.exe: stationary cube-mapped teapot.
    DrawTeapot(m_cubeMapMode);

    context->OMSetDepthStencilState(nullptr, 0);
    ID3D11ShaderResourceView* nullView = nullptr;
    context->PSSetShaderResources(0, 1, &nullView);
}

XMVECTOR Sample3DSceneRenderer::ArcballQuaternion(float pointerX, float pointerY) const
{
    // Direct port of the helper behind CSphereMapApp::MsgProc's arcball code
    // (sub_108D473), with radius R = 1.0.
    const Size logicalSize = m_deviceResources->GetLogicalSize();
    if (logicalSize.Width <= 0.0f || logicalSize.Height <= 0.0f)
    {
        return XMQuaternionIdentity();
    }

    const float x = 2.0f * pointerX / logicalSize.Width - 1.0f;
    const float y = 2.0f * pointerY / logicalSize.Height - 1.0f;
    const float radiusSquared = x * x + y * y;
    if (radiusSquared == 0.0f)
    {
        return XMQuaternionIdentity();
    }

    const float radius = std::sqrt(radiusSquared);
    float z;
    if (radius > 1.0f)
    {
        // Project onto the hyperbola outside the unit disk.
        z = 0.5f / radius;
    }
    else
    {
        z = std::sqrt(1.0f - radiusSquared);
    }

    XMVECTOR axis = XMVectorSet(y, -x, 0.0f, 0.0f);
    axis = XMVector3Normalize(axis);

    float t = std::sqrt((1.0f - z) * (1.0f - z) + radiusSquared) * 0.5f;
    // Windows headers define min/max macros; use the parenthesized form so
    // std::min / std::max are not expanded.
    t = (std::min)((std::max)(t, -1.0f), 1.0f);
    const float angle = 2.0f * std::asin(t);

    return XMQuaternionRotationAxis(axis, angle);
}

XMMATRIX Sample3DSceneRenderer::PointerRotation(float pointerX, float pointerY) const
{
    // D3DXMatrixRotationQuaternion, as called after sub_108D473.
    return XMMatrixRotationQuaternion(ArcballQuaternion(pointerX, pointerY));
}

void Sample3DSceneRenderer::StartTracking(float x, float y)
{
    // MsgProc WM_LBUTTONDOWN:
    //   m_dragBase = m_dragBase * transpose(Rotation(mouse))
    // so that the object under the pointer does not move at drag start.
    m_tracking = true;
    m_pointerX = x;
    m_pointerY = y;
    m_dragBase = XMMatrixMultiply(
        m_dragBase, XMMatrixTranspose(PointerRotation(x, y)));
}

void Sample3DSceneRenderer::TrackingUpdate(float x, float y)
{
    if (m_tracking)
    {
        m_pointerX = x;
        m_pointerY = y;
    }
}

void Sample3DSceneRenderer::StopTracking(float x, float y)
{
    if (!m_tracking)
    {
        return;
    }

    // MsgProc WM_LBUTTONUP:
    //   m_dragBase = m_dragBase * Rotation(mouse)
    // and m_view is left at m_dragBase * Translation(0,0,3).
    m_tracking = false;
    m_pointerX = x;
    m_pointerY = y;
    m_dragBase = XMMatrixMultiply(m_dragBase, PointerRotation(x, y));
    m_view = XMMatrixMultiply(m_dragBase, XMMatrixTranslation(0.0f, 0.0f, 3.0f));
}

void Sample3DSceneRenderer::CancelTracking()
{
    // Not present in the D3D9 sample (it relied on WM_LBUTTONUP); on losing
    // pointer capture, finish with the last known pointer position so the
    // current view does not jump on the next drag.
    if (m_tracking)
    {
        StopTracking(m_pointerX, m_pointerY);
    }
}

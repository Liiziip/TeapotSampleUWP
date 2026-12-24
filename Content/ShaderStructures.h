#pragma once

#include <DirectXMath.h>

namespace D3D_Teapot
{
    // Constant buffer for the sphere-mapped teapot. Sphere mode now uses a
    // dynamic, view-oriented environment map, so the reflection vector is
    // computed in view space (as in CubeMap.exe's dynamic Sphere fallback).
    // The CPU transposes every DirectXMath row-vector matrix before upload.
    struct SphereMapConstantBuffer
    {
        DirectX::XMFLOAT4X4 worldView;
        DirectX::XMFLOAT4X4 worldViewProj;
    };

    // Constant buffer for the six lobby walls (skybox pass).
    struct SkyboxConstantBuffer
    {
        DirectX::XMFLOAT4X4 worldViewProj;
    };

    // Constant buffer for the teapot while CubeMap mode is active. Both
    // matrices are world*view (camera-space reflection vector needs the view
    // space position/normal) and world*view*projection for clipping.
    struct CubeMapConstantBuffer
    {
        DirectX::XMFLOAT4X4 worldView;
        DirectX::XMFLOAT4X4 worldViewProj;
    };

    // Layout copied from D3DXLoadMeshFromX for teapot.x:
    // FVF = D3DFVF_XYZ | D3DFVF_NORMAL, stride 24.
    struct TeapotVertex
    {
        DirectX::XMFLOAT3 position;
        DirectX::XMFLOAT3 normal;
    };

    // Layout copied from D3DXLoadMeshFromX for lobby_skybox.x:
    // FVF = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1, stride 32.
    struct SkyboxVertex
    {
        DirectX::XMFLOAT3 position;
        DirectX::XMFLOAT3 normal;
        DirectX::XMFLOAT2 uv;
    };

    static_assert(sizeof(SphereMapConstantBuffer) == 128, "Unexpected SphereMapConstantBuffer size");
    static_assert(sizeof(SkyboxConstantBuffer) == 64, "Unexpected SkyboxConstantBuffer size");
    static_assert(sizeof(CubeMapConstantBuffer) == 128, "Unexpected CubeMapConstantBuffer size");
    static_assert(sizeof(TeapotVertex) == 24, "Unexpected TeapotVertex size");
    static_assert(sizeof(SkyboxVertex) == 32, "Unexpected SkyboxVertex size");
}

#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include <DirectXMath.h>
#include <wrl.h>

#include "ShaderStructures.h"
#include "..\Common\DeviceResources.h"
#include "..\Common\StepTimer.h"

namespace D3D_Teapot
{
    // Renders the original EnvMapping SphereMap scene: six textured lobby walls
    // (the D3D9 fixed-function skybox pass) followed by the sphere-mapped
    // teapot (the original vs_1.1 effect), with the original arcball mouse
    // camera, object auto-rotation and D3D9 perspective projection.
    class Sample3DSceneRenderer
    {
    public:
        explicit Sample3DSceneRenderer(const std::shared_ptr<DX::DeviceResources>& deviceResources);

        void CreateDeviceDependentResources();
        void CreateWindowSizeDependentResources();
        void ReleaseDeviceDependentResources();

        void Update(DX::StepTimer const& timer);
        void Render();

        // Pointer input, in DIPs relative to the CoreWindow client area.
        void StartTracking(float x, float y);
        void TrackingUpdate(float x, float y);
        void StopTracking(float x, float y);
        void CancelTracking();
        bool IsTracking() const { return m_tracking; }

        // Merged CubeMap.exe mode: the teapot stops spinning, a small airplane
        // flies through the lobby and the teapot samples a dynamic cube map
        // rendered from the skybox (plus the airplane) every frame.
        void SetCubeMapMode(bool enabled);
        bool IsCubeMapMode() const { return m_cubeMapMode; }

    private:
        struct AirplaneSubset
        {
            std::uint32_t startIndex;
            std::uint32_t indexCount;
            std::uint32_t textureIndex; // 0 = bihull.bmp, 1 = wings.bmp, ~0u = white
        };

        void LoadAssets(const std::vector<byte>& data);
        void CreateCubeMapResources();
        void CreateSphereMapResources();

        void DrawSkybox(const DirectX::XMMATRIX& view, const DirectX::XMMATRIX& projection, bool clampCoordinates);
        void DrawAirplane(const DirectX::XMMATRIX& view, const DirectX::XMMATRIX& projection);
        void DrawTeapot(bool cubeMode);
        void CaptureCubeMap();
        void CaptureSphereMap();

        DirectX::XMVECTOR ArcballQuaternion(float pointerX, float pointerY) const;
        DirectX::XMMATRIX PointerRotation(float pointerX, float pointerY) const;

    private:
        std::shared_ptr<DX::DeviceResources> m_deviceResources;

        // Geometry produced by D3DXLoadMeshFromX and packed by
        // tools\export_uwp_assets.py.
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_teapotVertexBuffer;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_teapotIndexBuffer;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_skyboxVertexBuffer;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_skyboxIndexBuffer;
        std::uint32_t m_teapotIndexCount = 0;
        std::uint32_t m_skyboxIndexCount = 0;
        std::uint32_t m_skyboxFaceCount = 0;

        // CubeMap.exe airplane data (D3DXLoadMeshFromX layout, stride 32).
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_airplaneVertexBuffer;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_airplaneIndexBuffer;
        std::uint32_t m_airplaneIndexCount = 0;
        std::vector<AirplaneSubset> m_airplaneSubsets;
        std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, 2> m_airplaneTextures;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_whiteTexture;

        std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, 6> m_skyboxTextures;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_sphereMapTexture;
        Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;

        // SphereMap mode's dynamic environment: a 512x512x6 view-oriented
        // skybox cube is encoded into a 1024x1024 RGBA8 sphere map every frame.
        Microsoft::WRL::ComPtr<ID3D11VertexShader> m_sphereEncodeVertexShader;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> m_sphereEncodePixelShader;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> m_envCubeTexture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_envCubeView;
        std::array<Microsoft::WRL::ComPtr<ID3D11RenderTargetView>, 6> m_envCubeFaceViews;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> m_envCubeDepthTexture;
        Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_envCubeDepthView;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> m_sphereMapTarget;
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_sphereMapRTV;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_encodeVertexBuffer;

        // Teapot pipeline.
        Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout;
        Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vertexShader;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pixelShader;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_constantBuffer;
        SphereMapConstantBuffer m_constantBufferData;

        // Skybox pipeline.
        Microsoft::WRL::ComPtr<ID3D11InputLayout> m_skyboxInputLayout;
        Microsoft::WRL::ComPtr<ID3D11VertexShader> m_skyboxVertexShader;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> m_skyboxPixelShader;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_skyboxConstantBuffer;
        SkyboxConstantBuffer m_skyboxConstantBufferData;

        // CubeMap pipeline: teapot cube-mapping shaders and a 256x256 dynamic
        // cube map rendered from the skybox + airplane.
        Microsoft::WRL::ComPtr<ID3D11InputLayout> m_cubeInputLayout;
        Microsoft::WRL::ComPtr<ID3D11VertexShader> m_cubeVertexShader;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> m_cubePixelShader;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_cubeConstantBuffer;
        CubeMapConstantBuffer m_cubeConstantBufferData;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_cubeMapView;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> m_cubeMapTexture;
        std::array<Microsoft::WRL::ComPtr<ID3D11RenderTargetView>, 6> m_cubeMapFaceViews;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> m_cubeDepthTexture;
        Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_cubeDepthView;
        Microsoft::WRL::ComPtr<ID3D11SamplerState> m_cubeSampler;
        Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthAlways;
        Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthLessEqual;

        // Matrices mirror the original CSphereMapApp members:
        // m_matWorld, m_matView, m_matViewProjection and the arcball base
        // matrix at +0x400. All are DirectX row-vector matrices.
        DirectX::XMMATRIX m_world;
        DirectX::XMMATRIX m_view;
        DirectX::XMMATRIX m_projection;
        DirectX::XMMATRIX m_dragBase;

        float m_pointerX = 0.0f;
        float m_pointerY = 0.0f;
        bool m_tracking = false;
        bool m_loadingComplete = false;
        bool m_cubeMapMode = false;
        DirectX::XMMATRIX m_planeWorld;
    };
}

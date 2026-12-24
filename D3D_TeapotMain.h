#pragma once

#include "Common\StepTimer.h"
#include "Common\DeviceResources.h"
#include "Content\Sample3DSceneRenderer.h"
#include "Content\SampleFpsTextRenderer.h"

// 在屏幕上呈现 Direct2D 和 3D 内容。
namespace D3D_Teapot
{
	class D3D_TeapotMain : public DX::IDeviceNotify
	{
	public:
		D3D_TeapotMain(const std::shared_ptr<DX::DeviceResources>& deviceResources);
		~D3D_TeapotMain();
		void CreateWindowSizeDependentResources();
		void Update();
		bool Render();

		// Pointer input forwarded from App's CoreWindow handlers. Coordinates
		// are DIPs relative to the CoreWindow client area.
		void StartTracking(float x, float y);
		void TrackingUpdate(float x, float y);
		void StopTracking(float x, float y);
		void CancelTracking();

		// IDeviceNotify
		virtual void OnDeviceLost();
		virtual void OnDeviceRestored();

	private:
		// 缓存的设备资源指针。
		std::shared_ptr<DX::DeviceResources> m_deviceResources;

		// TODO: 替换为你自己的内容呈现器。
		std::unique_ptr<Sample3DSceneRenderer> m_sceneRenderer;
		std::unique_ptr<SampleFpsTextRenderer> m_fpsTextRenderer;

		// 渲染循环计时器。
		DX::StepTimer m_timer;
	};
}
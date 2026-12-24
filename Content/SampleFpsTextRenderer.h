#pragma once

#include <string>
#include "..\Common\DeviceResources.h"
#include "..\Common\StepTimer.h"

namespace D3D_Teapot
{
	// Direct2D/DirectWrite HUD reproducing the original sample's yellow
	// two-line statistics text at the top-left of the client area.
	class SampleFpsTextRenderer
	{
	public:
		SampleFpsTextRenderer(const std::shared_ptr<DX::DeviceResources>& deviceResources);
		void CreateDeviceDependentResources();
		void ReleaseDeviceDependentResources();
		void Update(DX::StepTimer const& timer);
		void Render();

		// The "Airplane" checkbox drawn below the two statistics lines.
		// Main routes pointer presses here before passing them to the arcball.
		bool HitTestCubeMapCheckBox(float x, float y) const;
		void ToggleCubeMapCheckBox();
		bool IsCubeMapEnabled() const { return m_cubeMapEnabled; }

		// The "Unlock FPS" checkbox to the right of "Airplane". Toggling it
		// enables SyncInterval=0 + DXGI_PRESENT_ALLOW_TEARING in DeviceResources.
		bool HitTestUnlockFpsCheckBox(float x, float y) const;
		void ToggleUnlockFpsCheckBox();
		bool IsUnlockFpsEnabled() const { return m_unlockFpsEnabled; }

	private:
		// 缓存的设备资源指针。
		std::shared_ptr<DX::DeviceResources> m_deviceResources;

		// 与文本渲染相关的资源。
		std::wstring                                    m_text;
		std::wstring                                    m_adapterDescription;
		DWRITE_TEXT_METRICS	                            m_textMetrics;
		Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>    m_yellowBrush;
		Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>    m_checkBoxBrush;
		Microsoft::WRL::ComPtr<ID2D1DrawingStateBlock1> m_stateBlock;
		Microsoft::WRL::ComPtr<IDWriteTextLayout3>      m_textLayout;
		Microsoft::WRL::ComPtr<IDWriteTextFormat2>      m_textFormat;

		// Checkbox geometry and state. The rectangle is in the HUD's local
		// coordinate space (before the 4,2 translation applied in Render).
		D2D1_RECT_F	                                    m_checkBoxRect;
		D2D1_RECT_F	                                    m_unlockFpsCheckBoxRect;
		bool                                            m_cubeMapEnabled;
		bool                                            m_unlockFpsEnabled;
		bool                                            m_unlockFpsAvailable;
	};
}

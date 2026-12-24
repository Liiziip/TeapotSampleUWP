#include "pch.h"
#include "SampleFpsTextRenderer.h"

#include "Common/DirectXHelper.h"

#include <cstdio>

using namespace D3D_Teapot;
using namespace Microsoft::WRL;

// 初始化用于渲染文本的 D2D 资源。
SampleFpsTextRenderer::SampleFpsTextRenderer(const std::shared_ptr<DX::DeviceResources>& deviceResources) : 
	m_text(L""),
	m_deviceResources(deviceResources),
	m_checkBoxRect{},
	m_unlockFpsCheckBoxRect{},
	m_cubeMapEnabled(false),
	m_unlockFpsEnabled(false),
	m_unlockFpsAvailable(deviceResources->IsTearingSupported())
{
	ZeroMemory(&m_textMetrics, sizeof(DWRITE_TEXT_METRICS));

	// The original HUD uses bold yellow sans-serif text; Arial Bold is the
	// closest match to what the D3D9 sample drew with its GDI font.
	ComPtr<IDWriteTextFormat> textFormat;
	DX::ThrowIfFailed(
		m_deviceResources->GetDWriteFactory()->CreateTextFormat(
			L"Arial",
			nullptr,
			DWRITE_FONT_WEIGHT_BOLD,
			DWRITE_FONT_STYLE_NORMAL,
			DWRITE_FONT_STRETCH_NORMAL,
			17.0f,
			L"en-US",
			&textFormat
			)
		);

	DX::ThrowIfFailed(
		textFormat.As(&m_textFormat)
		);

	DX::ThrowIfFailed(
		m_textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR)
		);
	DX::ThrowIfFailed(
		m_textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING)
		);

	DX::ThrowIfFailed(
		m_deviceResources->GetD2DFactory()->CreateDrawingStateBlock(&m_stateBlock)
		);

	// The original D3D9 HUD's second line is the adapter description:
	// "HAL (pure hw vp): <adapter name>".  D3D11 exposes the same name via DXGI.
	ComPtr<IDXGIDevice> dxgiDevice;
	if (SUCCEEDED(m_deviceResources->GetD3DDevice()->QueryInterface(
			IID_PPV_ARGS(dxgiDevice.GetAddressOf()))))
	{
		ComPtr<IDXGIAdapter> adapter;
		if (SUCCEEDED(dxgiDevice->GetAdapter(adapter.GetAddressOf())))
		{
			DXGI_ADAPTER_DESC desc = {};
			if (SUCCEEDED(adapter->GetDesc(&desc)))
			{
				m_adapterDescription = desc.Description;
			}
		}
	}
	if (m_adapterDescription.empty())
	{
		m_adapterDescription = L"Direct3D 11 hardware device";
	}

	CreateDeviceDependentResources();
}

// 更新要显示的文本。
void SampleFpsTextRenderer::Update(DX::StepTimer const& timer)
{
	const Windows::Foundation::Size outputSize = m_deviceResources->GetOutputSize();

	wchar_t stats[256] = {};
	swprintf_s(
		stats,
		L"%.02f fps (%ux%u), X8R8G8B8 (D16)",
		static_cast<double>(timer.GetFramesPerSecond()),
		static_cast<unsigned int>(outputSize.Width),
		static_cast<unsigned int>(outputSize.Height));

	m_text = stats;
	m_text += L"\n";
	m_text += L"HAL (pure hw vp): ";
	m_text += m_adapterDescription;

	ComPtr<IDWriteTextLayout> textLayout;
	DX::ThrowIfFailed(
		m_deviceResources->GetDWriteFactory()->CreateTextLayout(
			m_text.c_str(),
			(uint32) m_text.length(),
			m_textFormat.Get(),
			800.0f, // 输入文本的最大宽度。
			70.0f, // 输入文本的最大高度。
			&textLayout
			)
		);

	DX::ThrowIfFailed(
		textLayout.As(&m_textLayout)
		);

	DX::ThrowIfFailed(
		m_textLayout->GetMetrics(&m_textMetrics)
		);

	// Place the checkbox just below the two FPS/adapter lines.
	const float checkBoxTop = m_textMetrics.height + 8.0f;
	m_checkBoxRect = D2D1::RectF(4.0f, checkBoxTop, 22.0f, checkBoxTop + 18.0f);

	// "Unlock FPS" checkbox to the right of the "Airplane" label.
	// Only shown when the swap chain supports tearing (otherwise unlocking
	// is not possible on this system).
	if (m_unlockFpsAvailable)
	{
		const float unlockLeft = m_checkBoxRect.right + 8.0f + 110.0f + 18.0f;
		m_unlockFpsCheckBoxRect = D2D1::RectF(
			unlockLeft, checkBoxTop, unlockLeft + 18.0f, checkBoxTop + 18.0f);
	}
}

// 将帧呈现到屏幕。
void SampleFpsTextRenderer::Render()
{
	ID2D1DeviceContext* context = m_deviceResources->GetD2DDeviceContext();

	context->SaveDrawingState(m_stateBlock.Get());
	context->BeginDraw();

	// Top-left, matching the original D3D9 HUD.
	D2D1::Matrix3x2F screenTranslation = D2D1::Matrix3x2F::Translation(4.0f, 2.0f);
	context->SetTransform(screenTranslation * m_deviceResources->GetOrientationTransform2D());

	context->DrawTextLayout(
		D2D1::Point2F(0.f, 0.f),
		m_textLayout.Get(),
		m_yellowBrush.Get()
		);

	// Checkbox below the FPS text. Both the box and the "Airplane" label are
	// clickable through HitTestCubeMapCheckBox(). This row is white while the
	// two original FPS/adapter lines above stay yellow.
	context->DrawRectangle(m_checkBoxRect, m_checkBoxBrush.Get(), 2.0f);
	if (m_cubeMapEnabled)
	{
		const float left = m_checkBoxRect.left;
		const float top = m_checkBoxRect.top;
		context->DrawLine(
			D2D1::Point2F(left + 3.5f, top + 9.0f),
			D2D1::Point2F(left + 7.5f, top + 13.5f),
			m_checkBoxBrush.Get(), 2.2f);
		context->DrawLine(
			D2D1::Point2F(left + 7.5f, top + 13.5f),
			D2D1::Point2F(left + 14.5f, top + 4.5f),
			m_checkBoxBrush.Get(), 2.2f);
	}
	context->DrawText(
		L"Airplane",
		8,
		m_textFormat.Get(),
		D2D1::RectF(
			m_checkBoxRect.right + 8.0f,
			m_checkBoxRect.top - 3.0f,
			m_checkBoxRect.right + 120.0f,
			m_checkBoxRect.bottom + 3.0f),
		m_checkBoxBrush.Get());

	// Second checkbox on the same row: toggles VSync / unlocked frame rate.
	if (m_unlockFpsAvailable)
	{
		context->DrawRectangle(m_unlockFpsCheckBoxRect, m_checkBoxBrush.Get(), 2.0f);
		if (m_unlockFpsEnabled)
		{
			const float left = m_unlockFpsCheckBoxRect.left;
			const float top = m_unlockFpsCheckBoxRect.top;
			context->DrawLine(
				D2D1::Point2F(left + 3.5f, top + 9.0f),
				D2D1::Point2F(left + 7.5f, top + 13.5f),
				m_checkBoxBrush.Get(), 2.2f);
			context->DrawLine(
				D2D1::Point2F(left + 7.5f, top + 13.5f),
				D2D1::Point2F(left + 14.5f, top + 4.5f),
				m_checkBoxBrush.Get(), 2.2f);
		}
		context->DrawText(
			L"Unlock FPS",
			10,
			m_textFormat.Get(),
			D2D1::RectF(
				m_unlockFpsCheckBoxRect.right + 8.0f,
				m_unlockFpsCheckBoxRect.top - 3.0f,
				m_unlockFpsCheckBoxRect.right + 140.0f,
				m_unlockFpsCheckBoxRect.bottom + 3.0f),
			m_checkBoxBrush.Get());
	}

	// 此处忽略 D2DERR_RECREATE_TARGET。此错误指示该设备
	// 丢失。将在下一次调用 Present 时对其进行处理。
	HRESULT hr = context->EndDraw();
	if (hr != D2DERR_RECREATE_TARGET)
	{
		DX::ThrowIfFailed(hr);
	}

	context->RestoreDrawingState(m_stateBlock.Get());
}

void SampleFpsTextRenderer::CreateDeviceDependentResources()
{
	// Yellow like the original GDI text: RGB(255, 255, 0).
	DX::ThrowIfFailed(
		m_deviceResources->GetD2DDeviceContext()->CreateSolidColorBrush(
			D2D1::ColorF(1.0f, 1.0f, 0.0f, 1.0f), &m_yellowBrush)
		);
	// The checkbox row below the statistics is white: RGB(255, 255, 255).
	DX::ThrowIfFailed(
		m_deviceResources->GetD2DDeviceContext()->CreateSolidColorBrush(
			D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &m_checkBoxBrush)
		);
}
void SampleFpsTextRenderer::ReleaseDeviceDependentResources()
{
	m_yellowBrush.Reset();
	m_checkBoxBrush.Reset();
}

bool SampleFpsTextRenderer::HitTestCubeMapCheckBox(float x, float y) const
{
	// Render translates the HUD by (4, 2); pointer coordinates from
	// CoreWindow are in the same DIP space as the Direct2D drawing.
	const float left = 4.0f + m_checkBoxRect.left;
	const float top = 2.0f + m_checkBoxRect.top;
	const float right = 4.0f + m_checkBoxRect.right + 120.0f; // include label
	const float bottom = 2.0f + m_checkBoxRect.bottom;
	return (x >= left - 2.0f && x <= right && y >= top - 2.0f && y <= bottom + 2.0f);
}

void SampleFpsTextRenderer::ToggleCubeMapCheckBox()
{
	m_cubeMapEnabled = !m_cubeMapEnabled;
}

bool SampleFpsTextRenderer::HitTestUnlockFpsCheckBox(float x, float y) const
{
	if (!m_unlockFpsAvailable)
	{
		return false;
	}

	// Same (4, 2) HUD translation as the Airplane checkbox; include the label.
	const float left = 4.0f + m_unlockFpsCheckBoxRect.left;
	const float top = 2.0f + m_unlockFpsCheckBoxRect.top;
	const float right = 4.0f + m_unlockFpsCheckBoxRect.right + 140.0f;
	const float bottom = 2.0f + m_unlockFpsCheckBoxRect.bottom;
	return (x >= left - 2.0f && x <= right && y >= top - 2.0f && y <= bottom + 2.0f);
}

void SampleFpsTextRenderer::ToggleUnlockFpsCheckBox()
{
	if (m_unlockFpsAvailable)
	{
		m_unlockFpsEnabled = !m_unlockFpsEnabled;
	}
}

#include "Renderer.hpp"
#include "Config.hpp"

Renderer::Renderer()
    : m_d2dFactory(nullptr),
      m_dwriteFactory(nullptr),
      m_renderTarget(nullptr),
      m_phosphorBrush(nullptr),
      m_textFormat(nullptr) {}

Renderer::~Renderer() {
    Cleanup();
}

bool Renderer::Initialize(HWND hwnd) {
    // Only create factories if they don't exist yet (avoids leak on reinit)
    if (!m_d2dFactory) {
        HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &m_d2dFactory);
        if (FAILED(hr)) return false;
    }

    if (!m_dwriteFactory) {
        HRESULT hr = DWriteCreateFactory(
            DWRITE_FACTORY_TYPE_SHARED,
            __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(&m_dwriteFactory)
        );
        if (FAILED(hr)) return false;
    }

    RECT rc;
    GetClientRect(hwnd, &rc);
    D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);

    HRESULT hr = m_d2dFactory->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(),
        D2D1::HwndRenderTargetProperties(hwnd, size),
        &m_renderTarget
    );
    if (FAILED(hr)) return false;

    // Green phosphor color
    hr = m_renderTarget->CreateSolidColorBrush(
        D2D1::ColorF(0.2f, 1.0f, 0.2f, 1.0f),
        &m_phosphorBrush
    );
    if (FAILED(hr)) return false;

    hr = m_dwriteFactory->CreateTextFormat(
        Config::FontFamily,
        nullptr,
        DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        Config::FontSize,
        L"en-us",
        &m_textFormat
    );
    if (FAILED(hr)) return false;

    return true;
}

void Renderer::Cleanup() {
    if (m_textFormat) { m_textFormat->Release(); m_textFormat = nullptr; }
    if (m_phosphorBrush) { m_phosphorBrush->Release(); m_phosphorBrush = nullptr; }
    if (m_renderTarget) { m_renderTarget->Release(); m_renderTarget = nullptr; }
    // Factories are NOT released here — they survive reinit.
    // They will be released in the destructor only.
}

void Renderer::BeginDraw() {
    if (m_renderTarget) {
        m_renderTarget->BeginDraw();
    }
}

void Renderer::EndDraw() {
    if (m_renderTarget) {
        HRESULT hr = m_renderTarget->EndDraw();
        if (hr == D2DERR_RECREATE_TARGET) {
            // Device lost — cleanup render target resources.
            // Factories survive, reinit will be triggered by main loop.
            Cleanup();
        }
    }
}

void Renderer::Clear() {
    if (m_renderTarget) {
        m_renderTarget->Clear(D2D1::ColorF(0.02f, 0.05f, 0.02f, 1.0f)); // Very dark green/black
    }
}

void Renderer::DrawTextW(const wchar_t* text, UINT32 length, float x, float y, float alpha, float globalBrightness) {
    if (!m_renderTarget || !m_phosphorBrush || !m_textFormat) return;

    D2D1_RECT_F layoutRect = D2D1::RectF(x, y, x + 2000.0f, y + 100.0f);
    
    // Temporarily adjust brush alpha and brightness
    float originalAlpha = m_phosphorBrush->GetOpacity();
    m_phosphorBrush->SetOpacity(alpha * globalBrightness);

    m_renderTarget->DrawText(
        text,
        length,
        m_textFormat,
        layoutRect,
        m_phosphorBrush,
        D2D1_DRAW_TEXT_OPTIONS_NONE,
        DWRITE_MEASURING_MODE_NATURAL
    );

    m_phosphorBrush->SetOpacity(originalAlpha);
}

void Renderer::DrawCursor(float x, float y, float width, float height, float alpha, float globalBrightness) {
    if (!m_renderTarget || !m_phosphorBrush) return;

    D2D1_RECT_F rect = D2D1::RectF(x, y, x + width, y + height);

    float originalAlpha = m_phosphorBrush->GetOpacity();
    m_phosphorBrush->SetOpacity(alpha * globalBrightness);

    m_renderTarget->FillRectangle(&rect, m_phosphorBrush);

    m_phosphorBrush->SetOpacity(originalAlpha);
}

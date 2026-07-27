#include "CRTPostEffect.hpp"
#include <vector>
#include <random>

CRTPostEffect::CRTPostEffect()
    : m_noiseBitmap(nullptr),
      m_noiseBrush(nullptr),
      m_scanlineBrush(nullptr),
      m_width(0), m_height(0) {}

CRTPostEffect::~CRTPostEffect() {
    CleanUp();
}

bool CRTPostEffect::Initialize(Renderer& renderer, int width, int height) {
    m_width = width;
    m_height = height;

    auto rt = renderer.GetRenderTarget();
    if (!rt) return false;

    HRESULT hr = rt->CreateSolidColorBrush(
        D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.5f), // Semi-transparent black
        &m_scanlineBrush
    );
    if (FAILED(hr)) return false;

    GenerateNoiseBitmap(renderer);

    return true;
}

void CRTPostEffect::GenerateNoiseBitmap(Renderer& renderer) {
    auto rt = renderer.GetRenderTarget();
    if (!rt) return;

    const int noiseSize = 256;
    std::vector<UINT32> pixels(noiseSize * noiseSize);
    
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dis(0, 255);

    for (int i = 0; i < noiseSize * noiseSize; ++i) {
        int val = dis(gen);
        // RGBA (Little Endian -> A B G R)
        // Set alpha to 255, and RGB to random grayscale
        pixels[i] = (255 << 24) | (val << 16) | (val << 8) | val;
    }

    D2D1_BITMAP_PROPERTIES props;
    props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    props.dpiX = 96.0f;
    props.dpiY = 96.0f;

    HRESULT hr = rt->CreateBitmap(
        D2D1::SizeU(noiseSize, noiseSize),
        pixels.data(),
        noiseSize * 4,
        props,
        &m_noiseBitmap
    );

    if (SUCCEEDED(hr) && m_noiseBitmap) {
        D2D1_BITMAP_BRUSH_PROPERTIES brushProps = D2D1::BitmapBrushProperties(
            D2D1_EXTEND_MODE_WRAP,
            D2D1_EXTEND_MODE_WRAP,
            D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
        );

        rt->CreateBitmapBrush(
            m_noiseBitmap,
            brushProps,
            &m_noiseBrush
        );
    }
}

void CRTPostEffect::Render(Renderer& renderer, float scanlinePhase, float glowIntensity) {
    auto rt = renderer.GetRenderTarget();
    if (!rt) return;

    // Draw scanlines (every other pixel line, adjusted by phase)
    if (m_scanlineBrush) {
        int phaseOffset = static_cast<int>(scanlinePhase) % 4;
        for (int y = phaseOffset; y < m_height; y += 4) {
            D2D1_RECT_F rect = D2D1::RectF(0.0f, (float)y, (float)m_width, (float)(y + 2));
            rt->FillRectangle(&rect, m_scanlineBrush);
        }
    }

    // Draw noise overlay
    if (m_noiseBrush) {
        float originalAlpha = m_noiseBrush->GetOpacity();
        m_noiseBrush->SetOpacity(glowIntensity); // Use dynamic intensity

        D2D1_RECT_F screenRect = D2D1::RectF(0.0f, 0.0f, (float)m_width, (float)m_height);
        rt->FillRectangle(&screenRect, m_noiseBrush);

        m_noiseBrush->SetOpacity(originalAlpha);
    }
}

void CRTPostEffect::CleanUp() {
    if (m_scanlineBrush) { m_scanlineBrush->Release(); m_scanlineBrush = nullptr; }
    if (m_noiseBrush) { m_noiseBrush->Release(); m_noiseBrush = nullptr; }
    if (m_noiseBitmap) { m_noiseBitmap->Release(); m_noiseBitmap = nullptr; }
}

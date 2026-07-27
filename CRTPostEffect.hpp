#pragma once

#include "Renderer.hpp"
#include <windows.h>

class CRTPostEffect {
public:
    CRTPostEffect();
    ~CRTPostEffect();

    bool Initialize(Renderer& renderer, int width, int height);
    void Render(Renderer& renderer, float scanlinePhase = 0.0f, float glowIntensity = 0.03f);
    void CleanUp();

private:
    void GenerateNoiseBitmap(Renderer& renderer);

    ID2D1Bitmap* m_noiseBitmap;
    ID2D1BitmapBrush* m_noiseBrush;
    ID2D1SolidColorBrush* m_scanlineBrush;

    int m_width;
    int m_height;
};

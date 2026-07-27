#pragma once

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>

class Renderer {
public:
    Renderer();
    ~Renderer();

    bool Initialize(HWND hwnd);
    void Cleanup();
    void BeginDraw();
    void EndDraw();

    // Clears the screen to black
    void Clear();

    // Draws text at a specific coordinate
    void DrawTextW(const wchar_t* text, UINT32 length, float x, float y, float alpha = 1.0f, float globalBrightness = 1.0f);
    void DrawCursor(float x, float y, float width, float height, float alpha = 1.0f, float globalBrightness = 1.0f);

    ID2D1HwndRenderTarget* GetRenderTarget() const { return m_renderTarget; }
    ID2D1Factory* GetFactory() const { return m_d2dFactory; }

private:
    ID2D1Factory* m_d2dFactory;
    IDWriteFactory* m_dwriteFactory;
    ID2D1HwndRenderTarget* m_renderTarget;
    
    ID2D1SolidColorBrush* m_phosphorBrush;
    IDWriteTextFormat* m_textFormat;
};

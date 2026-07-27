#pragma once

#include "Renderer.hpp"
#include <vector>
#include <string>

class Terminal {
public:
    Terminal(int cols, int rows);

    // Appends a single character to the current cursor position, returns true if changed
    bool AppendChar(wchar_t c);

    // Appends a string, returns true if changed
    bool AppendString(const std::wstring& str);

    // Moves the cursor to the next line, scrolling if necessary
    bool NewLine();

    // Renders the text and the cursor
    void Render(Renderer& renderer, float offsetX = 0.0f, float offsetY = 0.0f, float cursorOffsetX = 0.0f, float cursorOffsetY = 0.0f, float brightness = 1.0f);

    // Updates state (e.g., cursor blinking), returns true if visually changed
    bool Update(float dt);

    void SetSize(int cols, int rows);

private:
    int m_cols;
    int m_rows;
    int m_cursorX;
    int m_cursorY;
    
    std::vector<std::wstring> m_lines;

    float m_cursorBlinkTimer;
    bool m_cursorVisible;
};

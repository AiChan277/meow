#include "Terminal.hpp"
#include "Config.hpp"
#include <algorithm>

Terminal::Terminal(int cols, int rows)
    : m_cols(cols), m_rows(rows), m_cursorX(0), m_cursorY(0),
      m_cursorBlinkTimer(0.0f), m_cursorVisible(true) {
    m_lines.resize(rows, L"");
}

void Terminal::SetSize(int cols, int rows) {
    m_cols = cols;
    if (rows > m_rows) {
        m_lines.resize(rows, L"");
    }
    m_rows = rows;
}

bool Terminal::AppendChar(wchar_t c) {
    if (c == L'\n') {
        return NewLine();
    }
    if (c == L'\r') {
        m_cursorX = 0;
        return true;
    }

    if (m_cursorY >= m_rows) {
        NewLine();
    }

    // Add or overwrite character in current line
    if (m_cursorX < m_cols) {
        if (m_cursorX < m_lines[m_cursorY].length()) {
            m_lines[m_cursorY][m_cursorX] = c;
        } else {
            m_lines[m_cursorY] += c;
        }
        m_cursorX++;
    } else {
        // Line wrap
        NewLine();
        m_lines[m_cursorY] += c;
        m_cursorX++;
    }

    // Keep cursor visible while typing
    m_cursorVisible = true;
    m_cursorBlinkTimer = 0.0f;
    return true;
}

bool Terminal::AppendString(const std::wstring& str) {
    bool changed = false;
    for (wchar_t c : str) {
        if (AppendChar(c)) {
            changed = true;
        }
    }
    return changed;
}

bool Terminal::NewLine() {
    m_cursorX = 0;
    m_cursorY++;

    if (m_cursorY >= m_rows) {
        // Clear the screen instead of scrolling
        for (int i = 0; i < m_rows; ++i) {
            m_lines[i] = L"";
        }
        m_cursorY = 0;
    }
    return true;
}

bool Terminal::Update(float dt) {
    bool changed = false;
    m_cursorBlinkTimer += dt * 1000.0f; // dt in seconds, config in ms
    if (m_cursorBlinkTimer >= Config::CursorBlinkIntervalMS) {
        m_cursorBlinkTimer = 0.0f;
        m_cursorVisible = !m_cursorVisible;
        changed = true;
    }
    return changed;
}

void Terminal::Render(Renderer& renderer, float offsetX, float offsetY, float cursorOffsetX, float cursorOffsetY, float brightness) {
    float startX = 20.0f + offsetX;
    float startY = 20.0f + offsetY;

    for (int i = 0; i < m_rows; ++i) {
        if (!m_lines[i].empty()) {
            renderer.DrawTextW(
                m_lines[i].c_str(), 
                static_cast<UINT32>(m_lines[i].length()), 
                startX, 
                startY + i * Config::CharHeight, 
                1.0f,
                brightness
            );
        }
    }

    // Render cursor
    if (m_cursorVisible) {
        // Find cursor width (approximation or fixed)
        // Here we just use a fixed block cursor
        float cx = startX + m_cursorX * Config::CharWidth + cursorOffsetX;
        float cy = startY + m_cursorY * Config::CharHeight + cursorOffsetY;
        renderer.DrawCursor(cx, cy, Config::CharWidth, Config::CharHeight, 0.8f, brightness);
    }
}

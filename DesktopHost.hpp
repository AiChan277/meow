#pragma once

#include <windows.h>

class DesktopHost {
public:
    DesktopHost();
    ~DesktopHost();

    // Initializes the window and attaches it to the desktop background
    bool Initialize();

    // The main message pump. Returns false if WM_QUIT is received.
    bool ProcessMessages();

    bool Reinit();
    bool NeedsReinit() const { return m_needsReinit; }
    void ClearReinitFlag() { m_needsReinit = false; }

    // Returns true if the render target was lost (device lost, WorkerW destroyed, etc.)
    bool IsRenderTargetLost() const;

    HWND GetHWND() const { return m_renderHwnd; }

    // Dimensions of the rendering area
    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }

private:
    static LRESULT CALLBACK MessageWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK RenderWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

    bool CreateRenderWindow();

    HWND m_msgHwnd;
    HWND m_renderHwnd;
    int m_width;
    int m_height;
    bool m_needsReinit;
    UINT m_taskbarCreatedMsg;
};

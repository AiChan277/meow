#pragma once

#include <windows.h>
#include <string>
#include <functional>
#include <atomic>

class InputOverlay {
public:
    InputOverlay();
    ~InputOverlay();

    // Init: register global hotkeys, create overlay window.
    // onSend: callback saat user tekan Enter. Dipanggil dari main thread.
    // onVoiceToggle: callback saat user tekan voice hotkey. Param true=start, false=stop.
    bool Initialize(HINSTANCE hInstance,
                    std::function<void(const std::wstring&)> onSend,
                    std::function<void(bool)> onVoiceToggle);

    // Tampilkan overlay input
    void Show();

    // Sembunyikan overlay
    void Hide();

    // Set teks dari voice recognition (diposting via WM_USER)
    void SetText(const std::wstring& text);

    // Tampilkan status voice listening di overlay
    void SetListeningStatus(bool listening);

    HWND GetHWND() const { return m_hwnd; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void OnPaint();
    void OnChar(wchar_t c);
    void OnKeyDown(WPARAM key);
    void SendMessage();
    void CancelInput();
    void UpdateOverlay();

    HWND m_hwnd;
    std::wstring m_buffer;
    std::function<void(const std::wstring&)> m_onSend;
    std::function<void(bool)> m_onVoiceToggle;
    bool m_visible;
    bool m_listening;
    HFONT m_font;
    int m_width;
    int m_height;
    int m_posX;
    int m_posY;

    static constexpr int HK_TOGGLE_INPUT = 1;
    static constexpr int HK_TOGGLE_VOICE = 2;
    static constexpr UINT WM_SETTEXT_MSG = WM_USER + 100;
    static constexpr UINT WM_LISTENING_MSG = WM_USER + 101;
};

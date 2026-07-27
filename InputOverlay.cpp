#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include "InputOverlay.hpp"
#include <string>

InputOverlay::InputOverlay()
    : m_hwnd(nullptr)
    , m_visible(false)
    , m_listening(false)
    , m_font(nullptr)
    , m_width(600)
    , m_height(44)
    , m_posX(0)
    , m_posY(0)
{
}

InputOverlay::~InputOverlay() {
    if (m_hwnd) {
        UnregisterHotKey(m_hwnd, HK_TOGGLE_INPUT);
        UnregisterHotKey(m_hwnd, HK_TOGGLE_VOICE);
        DestroyWindow(m_hwnd);
    }
    if (m_font) DeleteObject(m_font);
}

bool InputOverlay::Initialize(HINSTANCE hInstance,
                               std::function<void(const std::wstring&)> onSend,
                               std::function<void(bool)> onVoiceToggle) {
    m_onSend = std::move(onSend);
    m_onVoiceToggle = std::move(onVoiceToggle);

    // Posisi tengah bawah monitor utama
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    m_posX = (screenW - m_width) / 2;
    m_posY = screenH - m_height - 60;

    // Daftarkan window class
    const wchar_t CLASS_NAME[] = L"MeowInputOverlayClass";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = InputOverlay::WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_IBEAM);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&wc);

    m_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
        CLASS_NAME,
        L"Meow Input",
        WS_POPUP,
        m_posX, m_posY, m_width, m_height,
        nullptr, nullptr, hInstance, this
    );

    if (!m_hwnd) return false;

    // Transparansi: alpha 220
    SetLayeredWindowAttributes(m_hwnd, 0, 220, LWA_ALPHA);

    // Font monospace hijau
    m_font = CreateFontW(
        22, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
    );

    // Register global hotkeys
    if (!RegisterHotKey(m_hwnd, HK_TOGGLE_INPUT, MOD_CONTROL | MOD_SHIFT, VK_SPACE)) {
        return false;
    }
    if (!RegisterHotKey(m_hwnd, HK_TOGGLE_VOICE, MOD_CONTROL | MOD_SHIFT, 'V')) {
        return false;
    }

    return true;
}

void InputOverlay::Show() {
    if (!m_hwnd) return;
    m_visible = true;
    m_buffer.clear();
    UpdateOverlay();
    ShowWindow(m_hwnd, SW_SHOW);
    SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    SetForegroundWindow(m_hwnd);
    SetFocus(m_hwnd);
}

void InputOverlay::Hide() {
    if (!m_hwnd) return;
    m_visible = false;
    ShowWindow(m_hwnd, SW_HIDE);
}

void InputOverlay::SetText(const std::wstring& text) {
    // Dipanggil dari thread lain — posting message ke window thread
    // Alokasi string di heap agar tetap valid sampai WndProc memproses
    auto* copy = new std::wstring(text);
    PostMessageW(m_hwnd, WM_SETTEXT_MSG, (WPARAM)copy, 0);
}

void InputOverlay::SetListeningStatus(bool listening) {
    m_listening = listening;
    if (m_visible && m_hwnd) {
        InvalidateRect(m_hwnd, nullptr, TRUE);
    }
}

void InputOverlay::UpdateOverlay() {
    // Update posisi + refresh
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    m_posX = (screenW - m_width) / 2;
    m_posY = screenH - m_height - 60;
    SetWindowPos(m_hwnd, nullptr, m_posX, m_posY, m_width, m_height, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(m_hwnd, nullptr, TRUE);
}

void InputOverlay::OnChar(wchar_t c) {
    if (c >= 32 && c != 127) {
        m_buffer += c;
        InvalidateRect(m_hwnd, nullptr, TRUE);
    }
}

void InputOverlay::OnKeyDown(WPARAM key) {
    switch (key) {
    case VK_RETURN:
        SendMessage();
        break;
    case VK_ESCAPE:
        CancelInput();
        break;
    case VK_BACK:
        if (!m_buffer.empty()) {
            m_buffer.pop_back();
            InvalidateRect(m_hwnd, nullptr, TRUE);
        }
        break;
    }
}

void InputOverlay::SendMessage() {
    if (!m_buffer.empty() && m_onSend) {
        m_onSend(m_buffer);
    }
    Hide();
}

void InputOverlay::CancelInput() {
    Hide();
}

void InputOverlay::OnPaint() {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(m_hwnd, &ps);

    // Background hitam
    RECT rc;
    GetClientRect(m_hwnd, &rc);
    HBRUSH bgBrush = CreateSolidBrush(RGB(0, 5, 0));
    FillRect(hdc, &rc, bgBrush);
    DeleteObject(bgBrush);

    // Border hijau
    HPEN borderPen = CreatePen(PS_SOLID, 2, RGB(0, 180, 0));
    HGDIOBJ oldPen = SelectObject(hdc, borderPen);
    HBRUSH nullBrush = (HBRUSH)GetStockObject(NULL_BRUSH);
    HGDIOBJ oldBrush = SelectObject(hdc, nullBrush);
    Rectangle(hdc, 0, 0, rc.right, rc.bottom);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    DeleteObject(borderPen);

    // Teks
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(50, 255, 50));
    HGDIOBJ oldFont = SelectObject(hdc, m_font);

    // Status indicator (voice / keyboard)
    RECT statusRect = {8, 8, 80, 36};
    if (m_listening) {
        DrawTextW(hdc, L"\U0001F399 Listening", -1, &statusRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        DrawTextW(hdc, L">", -1, &statusRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    // Teks buffer + kursor
    RECT textRect = {90, 8, rc.right - 12, 36};
    std::wstring displayText = m_buffer + L"|";
    DrawTextW(hdc, displayText.c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, oldFont);
    EndPaint(m_hwnd, &ps);
}

LRESULT CALLBACK InputOverlay::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    InputOverlay* self = nullptr;

    if (msg == WM_NCCREATE) {
        CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<InputOverlay*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
        return TRUE;
    }

    self = reinterpret_cast<InputOverlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
    case WM_HOTKEY:
        if (self) {
            if (wp == HK_TOGGLE_INPUT) {
                if (self->m_visible) {
                    self->Hide();
                } else {
                    self->m_listening = false;
                    self->Show();
                }
            } else if (wp == HK_TOGGLE_VOICE && self->m_onVoiceToggle) {
                // Voice toggle: toggle listening state
                self->m_onVoiceToggle(!self->m_listening);
            }
        }
        return 0;

    case WM_CHAR:
        if (self && self->m_visible) {
            self->OnChar((wchar_t)wp);
        }
        return 0;

    case WM_KEYDOWN:
        if (self && self->m_visible) {
            self->OnKeyDown(wp);
        }
        return 0;

    case WM_PAINT:
        if (self) {
            self->OnPaint();
        }
        return 0;

    case WM_SETTEXT_MSG:
        if (self) {
            auto* copy = reinterpret_cast<std::wstring*>(wp);
            if (copy) {
                self->m_buffer = *copy;
                delete copy;
                InvalidateRect(hwnd, nullptr, TRUE);
            }
        }
        return 0;

    case WM_DESTROY:
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

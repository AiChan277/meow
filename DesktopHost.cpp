#include "DesktopHost.hpp"
#include "WorkerW.hpp"
#include <windows.h>
#include <fstream>
#include <string>

extern void Log(const std::string& msg);

DesktopHost::DesktopHost() 
    : m_msgHwnd(nullptr), m_renderHwnd(nullptr), m_width(0), m_height(0), m_needsReinit(false) 
{
    m_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
}

DesktopHost::~DesktopHost() {
    if (m_renderHwnd) {
        DestroyWindow(m_renderHwnd);
        m_renderHwnd = nullptr;
    }
    if (m_msgHwnd) {
        DestroyWindow(m_msgHwnd);
        m_msgHwnd = nullptr;
    }
}

bool DesktopHost::Initialize() {
    HINSTANCE hInstance = GetModuleHandleW(nullptr);

    const wchar_t MSG_CLASS_NAME[] = L"RetroWallpaperMsgClass";
    WNDCLASSW wcMsg{};
    wcMsg.lpfnWndProc = DesktopHost::MessageWindowProc;
    wcMsg.hInstance = hInstance;
    wcMsg.lpszClassName = MSG_CLASS_NAME;
    RegisterClassW(&wcMsg);

    const wchar_t RENDER_CLASS_NAME[] = L"RetroWallpaperRenderClass";
    WNDCLASSW wcRender{};
    wcRender.style = CS_HREDRAW | CS_VREDRAW;
    wcRender.lpfnWndProc = DesktopHost::RenderWindowProc;
    wcRender.hInstance = hInstance;
    wcRender.lpszClassName = RENDER_CLASS_NAME;
    wcRender.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wcRender);

    m_msgHwnd = CreateWindowExW(
        0, MSG_CLASS_NAME, L"Retro Msg Hwnd",
        0, 0, 0, 0, 0,
        HWND_MESSAGE, nullptr, hInstance, this
    );

    if (!m_msgHwnd) {
        Log("DesktopHost: Failed to create message window!");
        return false;
    }

    WorkerW::SpawnWorkerW();
    return CreateRenderWindow();
}

bool DesktopHost::CreateRenderWindow() {
    HINSTANCE hInstance = GetModuleHandleW(nullptr);
    HWND workerw = WorkerW::GetWorkerW();

    Log("DesktopHost: GetWorkerW returned HWND " + std::to_string((uintptr_t)workerw));

    if (!workerw) {
        Log("DesktopHost: WorkerW handle is null!");
        return false;
    }

    wchar_t clsName[64] = {};
    GetClassNameW(workerw, clsName, 64);
    Log("DesktopHost: Parent window class: " + std::string(clsName, clsName + wcslen(clsName)));

    m_width  = GetSystemMetrics(SM_CXSCREEN);
    m_height = GetSystemMetrics(SM_CYSCREEN);

    // Create window natively as a child of WorkerW.
    // This is the standard, rock-solid method for wallpaper applications on Windows 10/11.
    m_renderHwnd = CreateWindowExW(
        0, // WS_EX_NOACTIVATE is usually not strictly required for a pure child window
        L"RetroWallpaperRenderClass",
        L"Retro Wallpaper Render",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, // Add WS_CLIPSIBLINGS to prevent overlapping painting with icons
        0, 0, m_width, m_height,
        workerw, // Directly parent to WorkerW or Progman
        nullptr,
        hInstance,
        this
    );

    if (!m_renderHwnd) {
        Log("DesktopHost: CreateWindowExW failed! Error: " + std::to_string(GetLastError()));
        return false;
    }

    // Place the window exactly behind SHELLDLL_DefView (if it exists in this parent)
    HWND shellDefView = FindWindowExW(workerw, nullptr, L"SHELLDLL_DefView", nullptr);
    if (shellDefView) {
        // hWndInsertAfter = shellDefView means m_renderHwnd is placed AFTER shellDefView in Z-order
        // Lower in Z-order means it renders first (behind). This puts it perfectly behind icons!
        SetWindowPos(m_renderHwnd, shellDefView, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        Log("DesktopHost: Placed behind SHELLDLL_DefView in Z-order.");
    } else {
        SetWindowPos(m_renderHwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        Log("DesktopHost: Placed at HWND_BOTTOM.");
    }

    Log("DesktopHost: Render window created successfully natively as child. HWND: " + std::to_string((uintptr_t)m_renderHwnd));
    return true;
}

bool DesktopHost::Reinit() {
    Log("DesktopHost: Reinit called.");
    if (m_renderHwnd) {
        DestroyWindow(m_renderHwnd);
        m_renderHwnd = nullptr;
    }

    WorkerW::SpawnWorkerW();
    ClearReinitFlag();
    return CreateRenderWindow();
}

bool DesktopHost::IsRenderTargetLost() const {
    if (!m_renderHwnd) return true;
    if (!IsWindow(m_renderHwnd)) return true;

    HWND parent = GetParent(m_renderHwnd);
    if (!parent || !IsWindow(parent)) return true;

    return false;
}

bool DesktopHost::ProcessMessages() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            return false;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return true;
}

LRESULT CALLBACK DesktopHost::MessageWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_NCCREATE) {
        CREATESTRUCTW* pCreate = reinterpret_cast<CREATESTRUCTW*>(lParam);
        DesktopHost* pState = reinterpret_cast<DesktopHost*>(pCreate->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pState));
        return TRUE;
    }

    DesktopHost* pState = reinterpret_cast<DesktopHost*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (pState) {
        if (uMsg == pState->m_taskbarCreatedMsg || uMsg == WM_DISPLAYCHANGE || 
            uMsg == WM_SETTINGCHANGE || uMsg == WM_DPICHANGED) {
            pState->m_needsReinit = true;
            return 0;
        }
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

LRESULT CALLBACK DesktopHost::RenderWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_NCCREATE) {
        CREATESTRUCTW* pCreate = reinterpret_cast<CREATESTRUCTW*>(lParam);
        DesktopHost* pState = reinterpret_cast<DesktopHost*>(pCreate->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pState));
        return TRUE;
    }

    switch (uMsg) {
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        return 0;
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}
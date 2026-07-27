#include "DesktopHost.hpp"
#include "Renderer.hpp"
#include "Terminal.hpp"
#include "MessageQueue.hpp"
#include "TypingAnimator.hpp"
#include "EventManager.hpp"
#include "CRTPostEffect.hpp"
#include "OLEDSaver.hpp"
#include "Config.hpp"
#include <windows.h>
#include <shellapi.h>
#include <chrono>
#include <thread>
#include <fstream>

std::ofstream g_log("debug.log");

void Log(const std::string& msg) {
    if (g_log.is_open()) {
        g_log << msg << std::endl;
        g_log.flush();
    }
}

bool IsFullscreenAppRunning() {
    QUERY_USER_NOTIFICATION_STATE state;
    if (SUCCEEDED(SHQueryUserNotificationState(&state))) {
        if (state == QUNS_RUNNING_D3D_FULL_SCREEN || 
            state == QUNS_PRESENTATION_MODE || 
            state == QUNS_BUSY) {
            return true;
        }
    }
    return false;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    Log("=== Application Starting ===");

    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    // Single-instance mutex check removed to allow instant relaunch

    DesktopHost host;
    if (!host.Initialize()) {
        Log("ERROR: DesktopHost::Initialize failed!");
        return 1;
    }

    Log("DesktopHost initialized. HWND: " + std::to_string((uintptr_t)host.GetHWND()) + 
        " Size: " + std::to_string(host.GetWidth()) + "x" + std::to_string(host.GetHeight()));

    Renderer renderer;
    if (!renderer.Initialize(host.GetHWND())) {
        Log("ERROR: Renderer::Initialize failed!");
        return 1;
    }
    Log("Renderer initialized successfully.");

    CRTPostEffect postEffect;
    if (!postEffect.Initialize(renderer, host.GetWidth(), host.GetHeight())) {
        Log("WARNING: CRTPostEffect::Initialize failed!");
    } else {
        Log("CRTPostEffect initialized.");
    }

    // We subtract 80 from height to account for the top padding (20px) and the Windows Taskbar at the bottom.
    // This ensures the auto-scroll never gets cut off!
    int cols = host.GetWidth() / Config::CharWidth;
    int rows = (host.GetHeight() - 80) / Config::CharHeight;
    Log("Terminal grid size: " + std::to_string(cols) + " cols x " + std::to_string(rows) + " rows");

    Terminal terminal(cols, rows);
    MessageQueue messageQueue;
    TypingAnimator animator(messageQueue, terminal);
    EventManager eventManager(messageQueue);
    OLEDSaver oledSaver;

    eventManager.Initialize();
    eventManager.TriggerBootSequence();

    auto prevTime = std::chrono::high_resolution_clock::now();
    MSG msg = {};
    bool running = true;
    bool dirty = true;
    float idleAccumulator = 0.0f;
    uint64_t frameCount = 0;

    Log("Entering main render loop...");

    while (running) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                Log("WM_QUIT received.");
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        if (!running) break;

        if (host.NeedsReinit() || host.IsRenderTargetLost()) {
            Log("Reinit required...");
            postEffect.CleanUp();
            renderer.Cleanup();

            if (!host.Reinit()) {
                Log("Reinit host failed, retrying in 2s...");
                std::this_thread::sleep_for(std::chrono::seconds(2));
                continue;
            }
            if (!renderer.Initialize(host.GetHWND())) {
                Log("Reinit renderer failed, retrying in 2s...");
                std::this_thread::sleep_for(std::chrono::seconds(2));
                continue;
            }
            postEffect.Initialize(renderer, host.GetWidth(), host.GetHeight());
            terminal.SetSize(
                (host.GetWidth() - 40) / Config::CharWidth, 
                (host.GetHeight() - 40) / Config::CharHeight
            );
            dirty = true;
            Log("Reinit successful.");
        }

        auto currTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<float> dt = currTime - prevTime;
        prevTime = currTime;

        if (IsFullscreenAppRunning()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }

        bool stateChanged = false;
        if (terminal.Update(dt.count())) stateChanged = true;
        if (animator.Update(dt.count())) stateChanged = true;
        eventManager.Update(dt.count());
        if (oledSaver.Update(dt.count())) stateChanged = true;

        if (stateChanged) {
            dirty = true;
            idleAccumulator = 0.0f;
        } else {
            idleAccumulator += dt.count();
        }

        if (dirty) {
            renderer.BeginDraw();
            renderer.Clear();

            terminal.Render(
                renderer, 
                oledSaver.GetOffsetX(), 
                oledSaver.GetOffsetY(), 
                oledSaver.GetCursorOffsetX(), 
                oledSaver.GetCursorOffsetY(), 
                oledSaver.GetBrightnessModifier()
            );
            postEffect.Render(
                renderer, 
                oledSaver.GetScanlinePhase(), 
                oledSaver.GetGlowIntensity()
            );

            renderer.EndDraw();
            dirty = false;
            frameCount++;

            if (frameCount == 1 || frameCount % 100 == 0) {
                Log("Rendered frame #" + std::to_string(frameCount));
            }
        }

        auto endTime = std::chrono::high_resolution_clock::now();
        auto frameDuration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - currTime).count();
        
        int targetDelay = (idleAccumulator > Config::IdleThresholdSeconds) 
                           ? Config::IdleFrameDelayMS 
                           : Config::FrameDelayMS;

        if (frameDuration < targetDelay) {
            std::this_thread::sleep_for(std::chrono::milliseconds(targetDelay - frameDuration));
        }
    }

    Log("Exiting main loop.");
    return 0;
}
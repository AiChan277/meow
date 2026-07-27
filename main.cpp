#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include "DesktopHost.hpp"
#include "Renderer.hpp"
#include "Terminal.hpp"
#include "MessageQueue.hpp"
#include "TypingAnimator.hpp"
#include "EventManager.hpp"
#include "CRTPostEffect.hpp"
#include "OLEDSaver.hpp"
#include "Config.hpp"
#include "AIProvider.hpp"
#include "InputOverlay.hpp"
#include "VoiceInput.hpp"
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

    // DIAGNOSTIK: pastikan WinMain tercapai
    MessageBoxW(nullptr, L"WinMain reached! App starting...", L"Meow Debug", MB_OK | MB_TOPMOST);

    // Juga tulis log ke file + OutputDebugString
    OutputDebugStringW(L"Meow: WinMain started\n");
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

    AIProvider aiProvider(messageQueue);
    if (!aiProvider.Initialize()) {
        Log("WARNING: AIProvider::Initialize failed! Falling back to hardcoded messages.");
    } else {
        Log("AIProvider initialized. Backend: " +
            (aiProvider.IsReady() ? std::string("ready") : std::string("not available")));
    }
    eventManager.SetAIProvider(&aiProvider);

    // === Input Overlay (keyboard chat) ===
    InputOverlay inputOverlay;
    VoiceInput voiceInput;

    auto onUserMessage = [&](const std::wstring& msg) {
        // Visual feedback di terminal: tampilkan pesan user
        messageQueue.Push(L"> " + msg);
        aiProvider.RequestWithUserMessage(msg);
        Log("User message sent to AI");
    };

    auto onVoiceToggle = [&](bool start) {
        if (start) {
            voiceInput.StartListening();
            inputOverlay.SetListeningStatus(true);
            // Tampilkan overlay sebentar untuk menampilkan status listening
            inputOverlay.Show();
            inputOverlay.SetText(L"");
        } else {
            voiceInput.StopListening();
            inputOverlay.SetListeningStatus(false);
            inputOverlay.Hide();
        }
    };

    auto onVoiceRecognized = [&](const std::wstring& text) {
        if (!text.empty()) {
            // Tampilkan teks yang dikenali + langsung kirim
            inputOverlay.SetText(text);
            aiProvider.RequestWithUserMessage(text);
            inputOverlay.SetListeningStatus(false);
            inputOverlay.Hide();
            Log("Voice recognized and sent to AI");
        }
    };

    if (!inputOverlay.Initialize(hInstance, onUserMessage, onVoiceToggle)) {
        Log("WARNING: InputOverlay::Initialize failed! Hotkeys may not work.");
    } else {
        Log("InputOverlay initialized.");
    }

    if (!voiceInput.Initialize(onVoiceRecognized)) {
        Log("WARNING: VoiceInput::Initialize failed! Voice recognition unavailable.");
    } else {
        Log("VoiceInput initialized.");
    }

    // Status AI — tunjukkan endpoint yang dipakai
    std::wstring aiStatus = L"AI: READY\n\n";
    aiStatus += L"Pastikan env var sudah di-set:\n";
    aiStatus += L"MEOW_AI_ENDPOINT = " + std::wstring(Config::AIApiEndpoint) + L"\n";
    aiStatus += L"MEOW_AI_MODEL = " + std::wstring(Config::AIModelName) + L"\n\n";
    aiStatus += L"Untuk Ollama: set endpoint ke http://localhost:11434/v1/chat/completions\n";
    aiStatus += L"Hotkeys:\nCtrl+Shift+Space = keyboard\nCtrl+Shift+V = voice";
    MessageBoxW(nullptr, aiStatus.c_str(), L"Meow AI Status", MB_OK | MB_TOPMOST);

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
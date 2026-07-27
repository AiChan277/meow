#pragma once

#include <string>

namespace Config {
    // Window settings
    inline constexpr int TargetFPS = 15;
    inline constexpr int IdleFPS = 3;          // FPS saat tidak ada animasi aktif
    inline constexpr int FrameDelayMS = 1000 / TargetFPS;
    inline constexpr int IdleFrameDelayMS = 1000 / IdleFPS;

    // Terminal settings
    inline constexpr int CharWidth = 12;
    inline constexpr int CharHeight = 24;
    inline constexpr int TypewriterDelayMinMS = 30;
    inline constexpr int TypewriterDelayMaxMS = 100;
    inline constexpr int CursorBlinkIntervalMS = 500;
    
    // Event settings
    inline constexpr int EventIntervalMinSeconds = 20;
    inline constexpr int EventIntervalMaxSeconds = 60;

    // Visual settings
    inline const wchar_t* FontFamily = L"Consolas";
    inline constexpr float FontSize = 20.0f;
    
    // OLED Burn-in settings
    inline constexpr int OLEDShiftIntervalMinSeconds = 20;
    inline constexpr int OLEDShiftIntervalMaxSeconds = 60;
    inline constexpr int OLEDBrightnessIntervalMinSeconds = 120;
    inline constexpr int OLEDBrightnessIntervalMaxSeconds = 300;

    // Idle detection: how many seconds of no state change before switching to idle FPS
    inline constexpr float IdleThresholdSeconds = 2.0f;
}

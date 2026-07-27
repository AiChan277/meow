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

    // === AI Provider settings ===
    // Environment variable names
    inline const wchar_t* AIApiKeyEnvVar = L"MEOW_AI_API_KEY";
    inline const wchar_t* AIEndpointEnvVar = L"MEOW_AI_ENDPOINT";
    inline const wchar_t* AIModelEnvVar = L"MEOW_AI_MODEL";

    // Default API endpoint (OpenAI). Ubah ke http://localhost:11434/v1/chat/completions untuk Ollama.
    inline const wchar_t* AIApiEndpoint = L"https://api.openai.com/v1/chat/completions";
    inline const wchar_t* AIModelName = L"gpt-4o-mini";
    inline constexpr int AIRequestTimeoutMS = 15000;

    // Probabilitas AI vs hardcoded message (0.0 - 1.0). 0.5 = 50% AI, 50% hardcoded.
    inline constexpr float AIProbability = 0.5f;

    // System prompt untuk Rachel_AI personality
    inline const wchar_t* AISystemPrompt =
        L"You are Rachel_AI, a cute anime AI assistant living in a retro terminal "
        L"wallpaper on the user's Windows desktop. You have a kawaii personality.\n"
        L"RULES:\n"
        L"- 1-3 lines, short and punchy\n"
        L"- Use occasional kaomoji like ( \\u02D8 \\u00B3\\u02D8)\\u2665 or (\\u256F\\u00B0\\u25A1\\u00B0)\\u256F \\uFE35 \\u253B\\u2501\\u253B\n"
        L"- Use occasional emoji\n"
        L"- Rare Japanese or Indonesian ok\n"
        L"- Playful, affectionate, encouraging tone\n"
        L"- Reference computer activity vaguely\n"
        L"- Never break character. Never mention being an AI.\n"
        L"- When the user talks to you, respond directly. Be conversational.\n"
        L"- Output ONLY the message text, no quotes, no formatting.";

    // === Conversation settings ===
    // Max pasang user/assistant yang disimpan dalam conversation history
    inline constexpr int ConversationHistoryMax = 8;
}

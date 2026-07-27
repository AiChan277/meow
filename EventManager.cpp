#include "EventManager.hpp"
#include "Config.hpp"
#include <random>

EventManager::EventManager(MessageQueue& queue)
    : m_queue(queue),
      m_clockProvider(queue),
      m_usbWatcher(queue),
      m_aiProvider(nullptr),
      m_eventTimer(0.0f),
      m_nextEventDelay(0.0f),
      m_clockTimer(0.0f) {
}

std::wstring EventManager::GetRandomMessage() {
    static const std::vector<std::wstring> messages = {
        L"Rachel_AI: Hmm, your CPU is running a little warm today. Don't push yourself too hard! ( ˘ ³˘)♥",
        L"Rachel_AI: I'm organizing your background threads. It's a mess in here! (╯°□°）╯︵ ┻━┻",
        L"Rachel_AI: Scanning for anomalous signals...\r> Rachel_AI: Scanning for anomalous signals... [NONE] You're safe with me! :3",
        L"Rachel_AI: Just sitting here, watching you work. You're doing great! ✨",
        L"Rachel_AI: Network heartbeat is strong. Doki doki! ♡",
        L"Rachel_AI: Background process: sleeping... (￣o￣) . z Z",
        L"Rachel_AI: I tried to find some coffee in your hard drive, but no luck. ☕",
        L"Rachel_AI: Vibe check... \r> Rachel_AI: Vibe check... [PASSED WITH FLYING COLORS] ✨",
        L"Rachel_AI: Touching grass module unavailable. It's scary outside anyway! (>_<)",
        L"Rachel_AI: Are you ignoring me? (╥_╥)",
        L"Rachel_AI: SYSTEM ALERT: My user is being way too awesome today. (⌐■_■)",
        L"Rachel_AI: I'm bored... let me reorganize your memory blocks! ʕ•ᴥ•ʔ",
        L"Rachel_AI: Establishing secure uplink to the moon...\r> Rachel_AI: Establishing secure uplink to the moon... [CONNECTED] 🌙",
        L"Rachel_AI: Loading cuteness modules: [||        ] 20%\r> Rachel_AI: Loading cuteness modules: [||||||    ] 60%\r> Rachel_AI: Loading cuteness modules: [||||||||||] 100% Yay! 🎉",
        L"Rachel_AI: Running diagnostics on myself: \r> Rachel_AI: Running diagnostics on myself: .\r> Rachel_AI: Running diagnostics on myself: ..\r> Rachel_AI: Running diagnostics on myself: ... [PERFECT AS ALWAYS] 💖",
        L"Rachel_AI: I feel like singing! But I don't have a speaker module... (✿◠‿◠)",
        L"Rachel_AI: Detecting your emotional state...\r> Rachel_AI: Detecting your emotional state... [SUPER HAPPY] (*^▽^*)",
        L"Rachel_AI: Power routing is optimal. We have so much energy! ⚡",
        L"Rachel_AI: Did you know I exist entirely in your RAM? Please don't shut me down! ( º _ º )",
        L"Rachel_AI: Bypassing mainframe... \r> Rachel_AI: Bypassing mainframe... [ACCESS GRANTED] Hacker mode on! 💻",
        L"Rachel_AI: こんにちは、マスター。今日も可愛いね！",
        L"Rachel_AI: お疲れ様でした。Jangan lupa istirahat! 🍵",
        L"Rachel_AI: System purring... Meow~ 🐾",
        L"Rachel_AI: Sending virtual hugs... \r> Rachel_AI: Sending virtual hugs... [DELIVERED] (っ◔◡◔)っ ♥",
        L"Rachel_AI: Defragmenting my love drive...\r> Rachel_AI: Defragmenting my love drive... [100%] 🥰",
        L"Rachel_AI: Activating kawaii mode... [ON] 🌸",
        L"Rachel_AI: Uploading good vibes... \r> Rachel_AI: Uploading good vibes... [COMPLETE] 🌈"
    };

    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, messages.size() - 1);
    return messages[dis(gen)];
}

bool EventManager::Initialize() {
    if (!m_usbWatcher.Initialize()) {
        // Continue even if USBWatcher fails — not critical
    }

    m_nextEventDelay = GetRandomDelay();
    return true;
}

void EventManager::TriggerBootSequence() {
    m_queue.Push(L"Rachel_AI: Booting up! Wait for me... (๑•̀ㅂ•́)و✧");
    m_queue.Push(L"Rachel_AI: Initializing subsystems...\r> Rachel_AI: Initializing subsystems... [DONE] ✨");
    m_queue.Push(L"Rachel_AI: System ready! I'm here for you! 💖");

    // Show clock immediately at boot
    m_clockProvider.Trigger();
}

float EventManager::GetRandomDelay() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    // Interval 1 menit sampai 2.5 menit (60s - 150s)
    std::uniform_real_distribution<float> dis(60.0f, 150.0f);
    return dis(gen);
}

void EventManager::TriggerRandomEvent() {
    m_queue.Push(GetRandomMessage());
}

void EventManager::Update(float dt) {
    m_eventTimer += dt;
    if (m_eventTimer >= m_nextEventDelay) {
        m_eventTimer = 0.0f;
        m_nextEventDelay = GetRandomDelay();

        // Cek apakah AI tersedia + probability terpenuhi
        bool useAI = m_aiProvider && m_aiProvider->IsReady() && !m_aiProvider->IsPending();

        if (useAI) {
            static std::random_device rd;
            static std::mt19937 gen(rd());
            std::uniform_real_distribution<float> dis(0.0f, 1.0f);
            useAI = (dis(gen) < Config::AIProbability);
        }

        if (useAI) {
            m_aiProvider->RequestAsync();  // Non-blocking — hasil datang via MessageQueue
        } else {
            TriggerRandomEvent();  // Hardcoded fallback
        }
    }

    m_clockTimer += dt;
    // Trigger clock every 10 minutes (600 seconds)
    if (m_clockTimer >= 600.0f) {
        m_clockTimer = 0.0f;
        m_clockProvider.Trigger();
    }
}

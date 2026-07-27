#pragma once

#include "MessageQueue.hpp"
#include "ClockProvider.hpp"
#include "USBWatcher.hpp"
#include "AIProvider.hpp"
#include <vector>
#include <string>

class EventManager {
public:
    EventManager(MessageQueue& queue);

    bool Initialize();
    void Update(float dt);

    // Queue boot sequence messages (called once at startup)
    void TriggerBootSequence();

    // Set AI provider (optional — jika tidak diset, hanya hardcoded yang dipakai)
    void SetAIProvider(AIProvider* provider) { m_aiProvider = provider; }

private:
    MessageQueue& m_queue;
    ClockProvider m_clockProvider;
    USBWatcher m_usbWatcher;
    AIProvider* m_aiProvider;

    float m_eventTimer;
    float m_nextEventDelay;

    float m_clockTimer;

    std::wstring GetRandomMessage();
    float GetRandomDelay();
    void TriggerRandomEvent();
};

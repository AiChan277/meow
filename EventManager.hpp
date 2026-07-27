#pragma once

#include "MessageQueue.hpp"
#include "ClockProvider.hpp"
#include "USBWatcher.hpp"
#include <vector>
#include <string>

class EventManager {
public:
    EventManager(MessageQueue& queue);

    bool Initialize();
    void Update(float dt);

    // Queue boot sequence messages (called once at startup)
    void TriggerBootSequence();

private:
    MessageQueue& m_queue;
    ClockProvider m_clockProvider;
    USBWatcher m_usbWatcher;

    float m_eventTimer;
    float m_nextEventDelay;

    float m_clockTimer;

    std::wstring GetRandomMessage();
    float GetRandomDelay();
    void TriggerRandomEvent();
};

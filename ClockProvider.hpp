#pragma once

#include "MessageQueue.hpp"

class ClockProvider {
public:
    ClockProvider(MessageQueue& queue);

    // Should be called periodically, e.g., once a minute
    void Trigger();

private:
    MessageQueue& m_queue;
};

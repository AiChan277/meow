#pragma once

#include "MessageQueue.hpp"
#include "Terminal.hpp"
#include <string>

class TypingAnimator {
public:
    TypingAnimator(MessageQueue& queue, Terminal& terminal);

    // Updates the animator, pulling messages and typing characters, returns true if visually changed
    bool Update(float dt);

private:
    MessageQueue& m_queue;
    Terminal& m_terminal;

    std::wstring m_currentMessage;
    size_t m_charIndex;
    float m_typeTimer;
    float m_nextTypeDelay;

    // Generates a random delay for the next character
    float GetRandomDelay();
};

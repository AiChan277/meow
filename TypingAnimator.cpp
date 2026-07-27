#include "TypingAnimator.hpp"
#include "Config.hpp"
#include <random>

TypingAnimator::TypingAnimator(MessageQueue& queue, Terminal& terminal)
    : m_queue(queue), m_terminal(terminal),
      m_charIndex(0), m_typeTimer(0.0f), m_nextTypeDelay(0.0f) {
}

float TypingAnimator::GetRandomDelay() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dis(
        static_cast<float>(Config::TypewriterDelayMinMS) / 1000.0f,
        static_cast<float>(Config::TypewriterDelayMaxMS) / 1000.0f
    );
    return dis(gen);
}

bool TypingAnimator::Update(float dt) {
    bool changed = false;
    if (m_currentMessage.empty()) {
        auto msgOpt = m_queue.Pop();
        if (msgOpt.has_value()) {
            m_currentMessage = msgOpt.value();
            m_charIndex = 0;
            m_typeTimer = 0.0f;
            m_nextTypeDelay = GetRandomDelay();
            
            // Add prefix
            m_terminal.AppendString(L"> ");
            changed = true;
        }
    }

    if (!m_currentMessage.empty()) {
        m_typeTimer += dt;
        while (m_typeTimer >= m_nextTypeDelay && m_charIndex < m_currentMessage.length()) {
            m_typeTimer -= m_nextTypeDelay;
            m_terminal.AppendChar(m_currentMessage[m_charIndex]);
            m_charIndex++;
            m_nextTypeDelay = GetRandomDelay();
            changed = true;
        }

        if (m_charIndex >= m_currentMessage.length()) {
            m_terminal.NewLine();
            m_terminal.NewLine(); // extra space between events
            m_currentMessage.clear();
            changed = true;
        }
    }
    return changed;
}

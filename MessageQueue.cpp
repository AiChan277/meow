#include "MessageQueue.hpp"

void MessageQueue::Push(const std::wstring& msg) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_queue.push(msg);
}

std::optional<std::wstring> MessageQueue::Pop() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_queue.empty()) {
        return std::nullopt;
    }
    std::wstring msg = m_queue.front();
    m_queue.pop();
    return msg;
}

bool MessageQueue::IsEmpty() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_queue.empty();
}

#pragma once

#include <string>
#include <queue>
#include <mutex>
#include <optional>

class MessageQueue {
public:
    void Push(const std::wstring& msg);
    std::optional<std::wstring> Pop();
    bool IsEmpty() const;

private:
    std::queue<std::wstring> m_queue;
    mutable std::mutex m_mutex;
};

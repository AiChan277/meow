#include "ClockProvider.hpp"
#include <ctime>
#include <sstream>
#include <iomanip>

ClockProvider::ClockProvider(MessageQueue& queue)
    : m_queue(queue) {}

void ClockProvider::Trigger() {
    std::time_t t = std::time(nullptr);
    std::tm* tm_info = std::localtime(&t);

    std::wstringstream wss;
    wss << L"Current Time\n";
    wss << std::put_time(tm_info, L"%H:%M");

    m_queue.Push(wss.str());
}

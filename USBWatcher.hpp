#pragma once

#include "MessageQueue.hpp"
#include <windows.h>

class USBWatcher {
public:
    USBWatcher(MessageQueue& queue);
    ~USBWatcher();

    bool Initialize();

private:
    MessageQueue& m_queue;
    HWND m_hwnd;
    HDEVNOTIFY m_hDeviceNotify;

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    void HandleDeviceChange(WPARAM wParam, LPARAM lParam);
};

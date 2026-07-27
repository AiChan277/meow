#include "USBWatcher.hpp"
#include <dbt.h>
#include <iostream>
#include <initguid.h>

// GUID for USB devices
DEFINE_GUID(GUID_DEVINTERFACE_USB_DEVICE, 
    0xA5DCBF10, 0x6530, 0x11D2, 0x90, 0x1F, 0x00, 0xC0, 0x4F, 0xB9, 0x51, 0xED);

USBWatcher::USBWatcher(MessageQueue& queue)
    : m_queue(queue), m_hwnd(nullptr), m_hDeviceNotify(nullptr) {}

USBWatcher::~USBWatcher() {
    if (m_hDeviceNotify) {
        UnregisterDeviceNotification(m_hDeviceNotify);
    }
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
    }
}

bool USBWatcher::Initialize() {
    HINSTANCE hInstance = GetModuleHandleW(nullptr);
    const wchar_t CLASS_NAME[] = L"USBWatcherClass";

    WNDCLASSW wc = { };
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;

    RegisterClassW(&wc);

    m_hwnd = CreateWindowExW(
        0,
        CLASS_NAME,
        L"USBWatcherWindow",
        0, 0, 0, 0, 0,
        HWND_MESSAGE,
        nullptr,
        hInstance,
        this
    );

    if (!m_hwnd) return false;

    // Register for all USB device notifications
    DEV_BROADCAST_DEVICEINTERFACE_W NotificationFilter = {};
    NotificationFilter.dbcc_size = sizeof(DEV_BROADCAST_DEVICEINTERFACE_W);
    NotificationFilter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
    NotificationFilter.dbcc_classguid = GUID_DEVINTERFACE_USB_DEVICE;

    m_hDeviceNotify = RegisterDeviceNotificationW(
        m_hwnd,
        &NotificationFilter,
        DEVICE_NOTIFY_WINDOW_HANDLE
    );

    return m_hDeviceNotify != nullptr;
}

LRESULT CALLBACK USBWatcher::WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_NCCREATE) {
        CREATESTRUCT* pCreate = reinterpret_cast<CREATESTRUCT*>(lParam);
        USBWatcher* pState = reinterpret_cast<USBWatcher*>(pCreate->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pState));
    }

    USBWatcher* pState = reinterpret_cast<USBWatcher*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

    if (pState && uMsg == WM_DEVICECHANGE) {
        pState->HandleDeviceChange(wParam, lParam);
        return TRUE;
    }

    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

void USBWatcher::HandleDeviceChange(WPARAM wParam, LPARAM lParam) {
    if (wParam == DBT_DEVICEARRIVAL) {
        PDEV_BROADCAST_HDR pHdr = reinterpret_cast<PDEV_BROADCAST_HDR>(lParam);
        if (pHdr && pHdr->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE) {
            // A USB device was plugged in
            m_queue.Push(L"Hardware event: USB device connected.");
            m_queue.Push(L"Scanning device descriptor...\r> Scanning device descriptor... [OK]");
            m_queue.Push(L"Mounting interface...");
        } else if (pHdr && pHdr->dbch_devicetype == DBT_DEVTYP_VOLUME) {
            PDEV_BROADCAST_VOLUME pVol = reinterpret_cast<PDEV_BROADCAST_VOLUME>(pHdr);
            wchar_t driveLetter = L'?';
            for (int i = 0; i < 26; ++i) {
                if (pVol->dbcv_unitmask & (1 << i)) {
                    driveLetter = L'A' + i;
                    break;
                }
            }
            std::wstring msg = L"Mass storage detected: Drive ";
            msg += driveLetter;
            msg += L":\\ mounted [READ/WRITE]";
            m_queue.Push(msg);
        }
    } else if (wParam == DBT_DEVICEREMOVECOMPLETE) {
        PDEV_BROADCAST_HDR pHdr = reinterpret_cast<PDEV_BROADCAST_HDR>(lParam);
        if (pHdr && (pHdr->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE || pHdr->dbch_devicetype == DBT_DEVTYP_VOLUME)) {
            m_queue.Push(L"Hardware event: USB device disconnected.");
        }
    }
}

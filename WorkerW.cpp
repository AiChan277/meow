#include "WorkerW.hpp"
#include <windows.h>
#include <string>

extern void Log(const std::string& msg);

namespace WorkerW
{
    bool SpawnWorkerW()
    {
        HWND progman = FindWindowW(L"Progman", nullptr);
        if (!progman)
            return false;

        DWORD_PTR result = 0;
        // Standard call used by Lively/Wallpaper Engine to spawn the dedicated WorkerW behind desktop icons
        SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, &result);
        
        // Give Explorer a brief moment to create the window
        Sleep(50);
        return true;
    }

    HWND GetWorkerW()
    {
        HWND hwnds[2] = {nullptr, nullptr}; // [0] = shellWindow, [1] = lastEmptyWorkerW

        Log("GetWorkerW: Starting window enumeration.");

        EnumWindows(
            [](HWND topHwnd, LPARAM lParam) -> BOOL
            {
                HWND* p = reinterpret_cast<HWND*>(lParam);
                
                HWND shellDefView = FindWindowExW(topHwnd, nullptr, L"SHELLDLL_DefView", nullptr);
                if (shellDefView != nullptr)
                {
                    p[0] = topHwnd;
                    return FALSE;
                }

                wchar_t cls[64] = {};
                GetClassNameW(topHwnd, cls, 64);
                if (wcscmp(cls, L"WorkerW") == 0)
                {
                    p[1] = topHwnd;
                }

                return TRUE;
            },
            (LPARAM)hwnds);

        HWND shellWindow = hwnds[0];
        HWND lastEmptyWorkerW = hwnds[1];
        HWND targetParent = nullptr;

        if (shellWindow) {
            // First, look for the standard WorkerW sibling that Windows 10 creates
            targetParent = FindWindowExW(nullptr, shellWindow, L"WorkerW", nullptr);
            Log("GetWorkerW: Sibling search after shellWindow returned: " + std::to_string((uintptr_t)targetParent));

            if (!targetParent) {
                // If it fails, fallback to SHELLDLL_DefView directly!
                // This injects our window directly into the icon host, which guarantees it sits above the background but under icons.
                targetParent = FindWindowExW(shellWindow, nullptr, L"SHELLDLL_DefView", nullptr);
                Log("GetWorkerW: Using SHELLDLL_DefView directly as parent: " + std::to_string((uintptr_t)targetParent));
            }
        } else {
            Log("GetWorkerW: Failed to find any window containing SHELLDLL_DefView!");
            HWND progman = FindWindowW(L"Progman", nullptr);
            if (progman) {
                targetParent = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
            }
        }

        return targetParent;
    }
}
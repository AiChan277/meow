#pragma once

#include <windows.h>

namespace WorkerW {
    // Triggers the creation of a WorkerW window behind the desktop icons.
    // Returns true if SpawnWorkerW message was sent successfully.
    bool SpawnWorkerW();

    // Locates the WorkerW window handle behind the desktop icons.
    // Returns nullptr if not found (does NOT fall back to Progman).
    HWND GetWorkerW();
}

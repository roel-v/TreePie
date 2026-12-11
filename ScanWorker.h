#pragma once
#include "ScanCoordinator.h"

#define WM_COMPLETE (WM_USER + 0)
#define TIMER_WATCHER_BATCH 2
#define TIMER_STARTUP_PROGRESS 3
#define TIMER_REFRESH_SCHEDULER 1

DWORD WINAPI RunScanWorker(LPVOID argument);

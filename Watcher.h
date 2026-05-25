#pragma once

#include <windows.h>

#include <string>
#include <vector>

struct WatcherEventRecord {
    DWORD action;
    std::wstring relativePath;
};

struct WatcherEventBatch {
    unsigned long generation;
    std::wstring rootPath;
    std::vector<WatcherEventRecord> events;
    bool overflow;
    bool malformed;
    bool runtimeFailure;
    DWORD errorCode;
};

bool StartDirectoryWatcher(HWND notifyWindow, UINT notifyMessage, const std::wstring& rootPath,
                           unsigned long generation);
void StopDirectoryWatcher();
bool IsDirectoryWatcherRunning();

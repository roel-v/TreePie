#pragma once

#include <windows.h>

#include <memory>
#include <future>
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

std::shared_future<void> WatcherReady();
std::unique_ptr<WatcherEventBatch> TakeWatcherBatch();
bool StartDirectoryWatcher(HWND notifyWindow, UINT_PTR timerId, const std::wstring& rootPath,
                           unsigned long generation);
void StopDirectoryWatcher();
bool IsDirectoryWatcherRunning();

#pragma once

#include "Watcher.h"

#include <windows.h>

#include <string>

enum class WatcherStatus {
    Disabled,
    EnabledPendingRoot,
    WatchingActiveRoot,
    Unavailable,
    Dirty,
    Cooldown
};

class WatchCoordinator {
public:
    WatchCoordinator();

    void SetEnabled(bool enabled);
    bool IsEnabled() const;
    WatcherStatus Status() const;
    void SetStatus(WatcherStatus status);
    std::wstring StatusText() const;

    void Stop();
    bool Start(HWND notifyWindow, UINT_PTR timerId, const std::wstring& rootPath);
    bool IsCurrentBatch(const WatcherEventBatch& batch) const;
    void MarkRuntimeFailure();

private:
    bool enabled_;
    WatcherStatus status_;
    unsigned long activeGeneration_;
    std::wstring activeRoot_;
};

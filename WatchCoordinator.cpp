#include "WatchCoordinator.h"

#include "PathUtils.h"

WatchCoordinator::WatchCoordinator()
    : enabled_(false)
    , status_(WatcherStatus::Disabled)
    , activeGeneration_(0)
{
}

void WatchCoordinator::SetEnabled(bool enabled)
{
    enabled_ = enabled;
    status_ = enabled ? WatcherStatus::EnabledPendingRoot : WatcherStatus::Disabled;
}

bool WatchCoordinator::IsEnabled() const
{
    return enabled_;
}

WatcherStatus WatchCoordinator::Status() const
{
    return status_;
}

void WatchCoordinator::SetStatus(WatcherStatus status)
{
    status_ = status;
}

std::wstring WatchCoordinator::StatusText() const
{
    if (!enabled_ && status_ == WatcherStatus::Disabled) {
        return std::wstring();
    }

    switch (status_) {
    case WatcherStatus::Disabled:
        return L"watch: disabled";
    case WatcherStatus::EnabledPendingRoot:
        return L"watch: enabled (not active)";
    case WatcherStatus::WatchingActiveRoot:
        return L"watch: active";
    case WatcherStatus::Unavailable:
        return L"watch: unavailable";
    case WatcherStatus::Dirty:
        return L"watch: dirty";
    case WatcherStatus::Cooldown:
        return L"watch: cooldown";
    case WatcherStatus::Suppressed:
        return L"watch: suppressed";
    }

    return std::wstring();
}

void WatchCoordinator::Stop()
{
    StopDirectoryWatcher();
    activeRoot_.clear();
    ++activeGeneration_;
    status_ = enabled_ ? WatcherStatus::EnabledPendingRoot : WatcherStatus::Disabled;
}

bool WatchCoordinator::Start(HWND notifyWindow, UINT notifyMessage, const std::wstring& rootPath)
{
    if (rootPath.empty()) {
        StopDirectoryWatcher();
        activeRoot_.clear();
        ++activeGeneration_;
        status_ = WatcherStatus::Unavailable;
        return false;
    }

    if (IsDirectoryWatcherRunning() && DirectoryIndexKey(rootPath) == DirectoryIndexKey(activeRoot_)) {
        status_ = WatcherStatus::WatchingActiveRoot;
        return true;
    }

    StopDirectoryWatcher();
    activeRoot_ = rootPath;
    const unsigned long watcherGeneration = ++activeGeneration_;
    if (StartDirectoryWatcher(notifyWindow, notifyMessage, rootPath, watcherGeneration)) {
        status_ = WatcherStatus::WatchingActiveRoot;
        return true;
    }

    activeRoot_.clear();
    status_ = WatcherStatus::Unavailable;
    return false;
}

bool WatchCoordinator::IsCurrentBatch(const WatcherEventBatch& batch) const
{
    return batch.generation == activeGeneration_ &&
           DirectoryIndexKey(batch.rootPath) == DirectoryIndexKey(activeRoot_);
}

void WatchCoordinator::MarkRuntimeFailure()
{
    StopDirectoryWatcher();
    activeRoot_.clear();
    ++activeGeneration_;
    status_ = WatcherStatus::Unavailable;
}

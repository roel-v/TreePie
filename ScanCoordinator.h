#pragma once

#include "DirectoryModel.h"
#include "DirectoryScanner.h"
#include "SnapshotStore.h"
#include <optional>

#include <windows.h>

#include <atomic>
#include <future>
#include <mutex>
#include <memory>
#include <string>
#include <vector>

enum class ScanRequestKind {
    FullRoot,
    Subtree
};

struct ScanRequest {
    std::shared_future<void> watcherReady;
    bool trySnapshot = false;
    HWND notifyWindow;
    std::mutex* deliveryLock; // Owned by the session until all workers have joined.
    ScanRequestKind kind;
    unsigned long generation;
    std::wstring rootPath;
    std::wstring targetPath;
    std::wstring targetParentPath;
    std::wstring displayName;
    std::shared_ptr<std::atomic_bool> cancelFlag;
    std::shared_ptr<ScanProgress> progress;
};

struct VolumeSpace {
    ULONGLONG available = 0;
    ULONGLONG capacity = 0;
    std::wstring label;
};

struct ScanResult {
    VolumeSpace volumeSpace;
    std::optional<SnapshotAccess> cached;
    std::optional<SnapshotCapture> capture;
    ScanOutcome outcome = ScanOutcome::Complete;
    ScanRequestKind kind;
    unsigned long generation;
    std::unique_ptr<DirectoryNode> root;
    DirectoryModel::PathIndex pathIndex;
    std::wstring rootPath;
    std::wstring targetPath;
    std::wstring targetParentPath;
    std::wstring status;
    bool targetMissing;
    bool canceled;
};

class ScanCoordinator {
public:
    ScanCoordinator();
    ~ScanCoordinator();

    ScanCoordinator(const ScanCoordinator&) = delete;
    ScanCoordinator& operator=(const ScanCoordinator&) = delete;

    bool IsScanning() const;
    const ScanProgress* Progress() const { return progress_.get(); }
    bool IsCurrentResult(const ScanResult& result) const;
    bool Start(std::unique_ptr<ScanRequest> request, LPTHREAD_START_ROUTINE worker);
    void Supersede();
    void CompleteCurrent();
    void Shutdown();

private:
    void RetireWorker();
    std::vector<HANDLE> retiring_;

    HANDLE thread_;
    bool scanning_;
    unsigned long activeGeneration_;
    std::shared_ptr<std::atomic_bool> activeCancelFlag_;
    std::shared_ptr<ScanProgress> progress_;
};

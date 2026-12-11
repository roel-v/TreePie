#pragma once
#include "ScanCoordinator.h"
#include "SnapshotWriter.h"
#include "RefreshScheduler.h"
#include "WatchCoordinator.h"

class TreePieApp;
class ScanSession {
public:
    explicit ScanSession(TreePieApp& owner) : app(owner) {}
    const ScanProgress* Progress() const { return scanCoordinator.Progress(); }
    const std::wstring& RootPath() const { return rootPath_; }
    std::wstring status;
    bool IsWatchEnabled() const;
    std::wstring WatcherStatusText() const;
    void HandleRefreshSchedulerTimer();
    bool StartFullScan(bool trySnapshot = false);
    void ToggleWatchMode();
    bool StartSubtreeScanFromPath(const std::wstring& path);
    bool ApplyKnownDirectoryDeleteFromPath(const std::wstring& path);
    std::wstring CurrentStatusText();
    void Accept(std::unique_ptr<ScanResult> result);
    void Open(const std::wstring& path, bool watch);
    void TakeWatcherEvents();
    void Close();

private:
    TreePieApp& app;
    ScanCoordinator scanCoordinator;
    WatchCoordinator watchCoordinator;
    RefreshScheduler refreshScheduler;
    SnapshotWriter snapshotWriter;
    std::mutex resultDelivery;
    std::wstring rootPath_;
    std::wstring cachedCapture;
    bool verifyingFullRoot = false;
    bool AccountWatcherBatchForScheduler(const WatcherEventBatch& batch);
    bool SchedulerAllowsKnownDeleteRepair();
    bool QueuePartialRepairCandidateForWatcherEvent(const WatcherEventRecord& event, const std::wstring& eventPath);
    void NoteCheapRepairCompleted();
    void StopActiveWatcher();
    void StartWatcherForRoot(const std::wstring& rootPath);
    DirectoryNode* ClassifyKnownDirectoryDeleteRepair(const WatcherEventBatch& batch);
    void HandleWatcherBatch(WatcherEventBatch& batch, bool allowCheapDelete = true);
    bool StartScanRequest(std::unique_ptr<ScanRequest> request, const std::wstring& status);
    bool StartSubtreeScan(DirectoryNode* targetDirectory);
    bool ApplyKnownDirectoryDelete(DirectoryNode* targetDirectory, const std::wstring& status = L"Removed cached directory.", bool redraw = true);
    void Discard(ScanResult& result);
    bool PublishScanResult(ScanResult& result);
};

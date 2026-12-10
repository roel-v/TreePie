#pragma once

#include "DirectoryNode.h"
#include "Watcher.h"

#include <windows.h>

#include <deque>
#include <functional>
#include <string>
#include <vector>

enum class RefreshSchedulerState {
    Idle,
    Pending,
    Refreshing,
    Cooldown,
    Suppressed
};

enum class RefreshSchedulerTimerResult {
    None,
    Redraw,
    RedrawDirty
};

class RefreshScheduler {
public:
    RefreshScheduler();

    RefreshSchedulerState State() const;
    std::wstring StatusText() const;

    void MarkUncertainDirty();
    bool QueuePartialRepairCandidate(DirectoryNode* directory, DirectoryNode* rootDirectory);
    bool QueuePartialRepairCandidateForWatcherEvent(
        const WatcherEventRecord& event,
        const std::wstring& eventPath,
        DirectoryNode* rootDirectory,
        const std::function<DirectoryNode*(const std::wstring&)>& findIndexedDirectory,
        const std::function<DirectoryNode*(const std::wstring&)>& findNearestIndexedDirectory);

    bool AccountWatcherBatch(const WatcherEventBatch& batch, bool isScanning, HWND timerWindow);
    bool AllowsKnownDeleteRepair(bool isScanning) const;
    void NoteCheapRepairCompleted(HWND timerWindow);
    void NoteSubtreeRefreshPublished(HWND timerWindow);
    void NoteScanStarted(bool watchEnabled, HWND timerWindow);
    void NotePartialRefreshFailed(HWND timerWindow);
    void ResetAfterFullPublish(HWND timerWindow);

    RefreshSchedulerTimerResult HandleTimer(
        HWND timerWindow,
        bool isScanning,
        DirectoryNode* rootDirectory,
        const std::function<DirectoryNode*(const std::wstring&)>& findIndexedDirectory,
        const std::function<bool(DirectoryNode*)>& startSubtreeScan,
        std::wstring& scanStatus);

private:
    static ULONGLONG Now();
    static std::wstring FormatSeconds(ULONGLONG milliseconds);
    static size_t WatcherBatchPressure(const WatcherEventBatch& batch);

    void KillTimer(HWND timerWindow) const;
    void ScheduleTimer(HWND timerWindow, ULONGLONG now) const;
    ULONGLONG CurrentCooldownMilliseconds() const;
    void PruneEventTicks(ULONGLONG now);
    size_t AddEventPressure(size_t eventPressure, ULONGLONG now);
    void EnterSuppression(HWND timerWindow);
    void EnterCooldown(HWND timerWindow, ULONGLONG now);
    void ExtendCooldown(HWND timerWindow, ULONGLONG now);
    void EnterPending(HWND timerWindow, ULONGLONG now, bool isScanning);
    bool TryStartPendingPartialRefresh(
        bool isScanning,
        DirectoryNode* rootDirectory,
        const std::function<DirectoryNode*(const std::wstring&)>& findIndexedDirectory,
        const std::function<bool(DirectoryNode*)>& startSubtreeScan,
        std::wstring& scanStatus);

    RefreshSchedulerState state_;
    std::deque<ULONGLONG> eventTicks_;
    std::vector<std::wstring> pendingRepairPaths_;
    unsigned long dirtyGeneration_;
    int cooldownLevel_;
    ULONGLONG quietUntilTick_;
    bool uncertainDirty_;
    bool repairOverflow_;
};

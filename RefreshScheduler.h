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
    Cooldown
};

enum class RefreshSchedulerTimerResult {
    None,
    Redraw,
    RedrawDirty
};

class DirectoryModel;

class RefreshScheduler {
public:
    explicit RefreshScheduler(decltype(&GetTickCount64) clock = GetTickCount64);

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

    bool AccountWatcherBatch(const WatcherEventBatch& batch, HWND timerWindow);
    bool AllowsKnownDeleteRepair(bool isScanning) const;
    void NoteCheapRepairCompleted(HWND timerWindow);
    void NoteScanPublished(DirectoryModel& model);
    void NoteScanStarted(bool fullScan, HWND timerWindow);
    void NotePartialRefreshFailed(HWND timerWindow);
    void Reset(HWND timerWindow);

    RefreshSchedulerTimerResult HandleTimer(
        HWND timerWindow,
        bool isScanning,
        DirectoryNode* rootDirectory,
        const std::function<DirectoryNode*(const std::wstring&)>& findIndexedDirectory,
        const std::function<bool(DirectoryNode*)>& startSubtreeScan,
        std::wstring& scanStatus);

private:
    decltype(&GetTickCount64) clock_;
    static std::wstring FormatSeconds(ULONGLONG milliseconds);
    static size_t WatcherBatchPressure(const WatcherEventBatch& batch);

    void KillTimer(HWND timerWindow) const;
    void ScheduleTimer(HWND timerWindow, ULONGLONG now) const;
    void PruneEventTicks(ULONGLONG now);
    size_t AddEventPressure(size_t eventPressure, ULONGLONG now);
    void EnterCooldown(HWND timerWindow, ULONGLONG now);

    RefreshSchedulerState state_;
    std::deque<ULONGLONG> eventTicks_;
    std::vector<std::wstring> pendingRepairPaths_;
    ULONGLONG quietUntilTick_;
    ULONGLONG cooldownDeadline_ = 0;
    bool uncertainDirty_;
    bool repairOverflow_;
};

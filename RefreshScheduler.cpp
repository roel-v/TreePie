#include "RefreshScheduler.h"

#include "DirectoryModel.h"
#include "PathUtils.h"
#include <algorithm>

namespace {
const UINT_PTR kRefreshSchedulerTimerId = 1;
const ULONGLONG kSchedulerWindowMilliseconds = 10000;
const size_t kSchedulerStormEventThreshold = 20;
const ULONGLONG kSchedulerPendingQuietMilliseconds = 2000;
const ULONGLONG kSchedulerCooldownMilliseconds = 30000;
// A watched volume can keep receiving unrelated writes after a build finishes.
const ULONGLONG kMaxCooldownMilliseconds = 3 * kSchedulerCooldownMilliseconds;
const size_t kMaxPartialRepairsPerCycle = 1;
} // namespace

RefreshScheduler::RefreshScheduler()
    : state_(RefreshSchedulerState::Idle)
    , quietUntilTick_(0)
    , uncertainDirty_(false)
    , repairOverflow_(false)
{
}

RefreshSchedulerState RefreshScheduler::State() const
{
    return state_;
}

std::wstring RefreshScheduler::StatusText() const
{
    const ULONGLONG now = Now();
    switch (state_) {
    case RefreshSchedulerState::Idle:
        return std::wstring();
    case RefreshSchedulerState::Pending:
        return L"refresh: pending";
    case RefreshSchedulerState::Refreshing:
        return L"refresh: scanning";
    case RefreshSchedulerState::Cooldown:
        if (quietUntilTick_ > now) {
            return L"refresh: cooldown " + FormatSeconds(quietUntilTick_ - now);
        }
        return L"refresh: cooldown";
    }

    return std::wstring();
}

void RefreshScheduler::MarkUncertainDirty()
{
    uncertainDirty_ = true;
    pendingRepairPaths_.clear();
}

bool RefreshScheduler::QueuePartialRepairCandidate(DirectoryNode* directory, DirectoryNode* rootDirectory)
{
    if (!directory || directory == rootDirectory || uncertainDirty_ || repairOverflow_) {
        return false;
    }

    const std::wstring candidateKey = DirectoryIndexKey(directory->FullPath());
    for (std::vector<std::wstring>::const_iterator existing = pendingRepairPaths_.begin();
         existing != pendingRepairPaths_.end(); ++existing) {
        if (DirectoryModel::IsSameOrDescendantPath(candidateKey, *existing)) {
            return true;
        }
    }

    for (std::vector<std::wstring>::iterator existing = pendingRepairPaths_.begin();
         existing != pendingRepairPaths_.end();) {
        if (DirectoryModel::IsSameOrDescendantPath(*existing, candidateKey)) {
            existing = pendingRepairPaths_.erase(existing);
        } else {
            ++existing;
        }
    }

    if (pendingRepairPaths_.size() >= kMaxPartialRepairsPerCycle) {
        pendingRepairPaths_.clear();
        repairOverflow_ = true;
        return false;
    }

    pendingRepairPaths_.push_back(candidateKey);
    return true;
}

bool RefreshScheduler::QueuePartialRepairCandidateForWatcherEvent(
    const WatcherEventRecord& event,
    const std::wstring& eventPath,
    DirectoryNode* rootDirectory,
    const std::function<DirectoryNode*(const std::wstring&)>& findIndexedDirectory,
    const std::function<DirectoryNode*(const std::wstring&)>& findNearestIndexedDirectory)
{
    if (event.relativePath.empty() || event.action == FILE_ACTION_RENAMED_OLD_NAME ||
        event.action == FILE_ACTION_RENAMED_NEW_NAME) {
        MarkUncertainDirty();
        return false;
    }

    DirectoryNode* indexedDirectory = findIndexedDirectory(eventPath);
    if (event.action == FILE_ACTION_REMOVED && indexedDirectory) {
        MarkUncertainDirty();
        return false;
    }

    DirectoryNode* repairTarget = findNearestIndexedDirectory(eventPath);
    if (!repairTarget || repairTarget == rootDirectory) {
        MarkUncertainDirty();
        return false;
    }

    if (!QueuePartialRepairCandidate(repairTarget, rootDirectory)) {
        MarkUncertainDirty();
        return false;
    }

    return true;
}

bool RefreshScheduler::AccountWatcherBatch(const WatcherEventBatch& batch, HWND timerWindow)
{
    const ULONGLONG now = Now();
    const size_t rollingEventCount = AddEventPressure(WatcherBatchPressure(batch), now);
    if (rollingEventCount > kSchedulerStormEventThreshold) {
        EnterCooldown(timerWindow, now);
        return false;
    }

    if (state_ == RefreshSchedulerState::Cooldown) {
        // Light background activity can continue after a build finishes.
        return false;
    }

    state_ = RefreshSchedulerState::Pending;
    quietUntilTick_ = now + kSchedulerPendingQuietMilliseconds;
    ScheduleTimer(timerWindow, now);
    return true;
}

bool RefreshScheduler::AllowsKnownDeleteRepair(bool isScanning) const
{
    if (isScanning) {
        return false;
    }

    switch (state_) {
    case RefreshSchedulerState::Idle:
    case RefreshSchedulerState::Pending:
    case RefreshSchedulerState::Cooldown:
        return true;
    case RefreshSchedulerState::Refreshing:
        return false;
    }

    return false;
}

void RefreshScheduler::NoteCheapRepairCompleted(HWND timerWindow)
{
    if (state_ == RefreshSchedulerState::Pending && pendingRepairPaths_.empty() && !uncertainDirty_ && !repairOverflow_) {
        state_ = RefreshSchedulerState::Idle;
        quietUntilTick_ = 0;
        pendingRepairPaths_.clear();
        KillTimer(timerWindow);
    }
}

void RefreshScheduler::NoteScanPublished(DirectoryModel& model)
{
    // The replacement tree was scanned independently. Reapply dirtiness reported
    // while the worker was running, and keep the timer for those changes.
    if (state_ == RefreshSchedulerState::Refreshing) {
        state_ = RefreshSchedulerState::Idle;
    } else if (uncertainDirty_ || repairOverflow_) {
        model.MarkRootDirectoryDirty();
    } else {
        for (const auto& path : pendingRepairPaths_) {
            model.MarkNearestDirectoryDirtyFromPath(path);
        }
    }
}

void RefreshScheduler::NoteScanStarted(bool fullScan, HWND timerWindow)
{
    if (fullScan) {
        Reset(timerWindow);
    }
    state_ = RefreshSchedulerState::Refreshing;
    cooldownDeadline_ = 0;
    quietUntilTick_ = 0;
    KillTimer(timerWindow);
}

void RefreshScheduler::NotePartialRefreshFailed(HWND timerWindow)
{
    EnterCooldown(timerWindow, Now());
}

void RefreshScheduler::Reset(HWND timerWindow)
{
    state_ = RefreshSchedulerState::Idle;
    cooldownDeadline_ = 0;
    eventTicks_.clear();
    pendingRepairPaths_.clear();
    quietUntilTick_ = 0;
    uncertainDirty_ = false;
    repairOverflow_ = false;
    KillTimer(timerWindow);
}

RefreshSchedulerTimerResult RefreshScheduler::HandleTimer(
    HWND timerWindow,
    bool isScanning,
    DirectoryNode* rootDirectory,
    const std::function<DirectoryNode*(const std::wstring&)>& findIndexedDirectory,
    const std::function<bool(DirectoryNode*)>& startSubtreeScan,
    std::wstring& scanStatus)
{
    const ULONGLONG now = Now();
    if (quietUntilTick_ != 0 && now < quietUntilTick_) {
        ScheduleTimer(timerWindow, now);
        return RefreshSchedulerTimerResult::None;
    }

    if (state_ != RefreshSchedulerState::Pending && state_ != RefreshSchedulerState::Cooldown) {
        return RefreshSchedulerTimerResult::None;
    }
    if (isScanning) {
        quietUntilTick_ = now + kSchedulerPendingQuietMilliseconds;
        ScheduleTimer(timerWindow, now);
        return RefreshSchedulerTimerResult::None;
    }

    // Unknown paths, overflow and storms require a fresh snapshot of the root.
    DirectoryNode* target = rootDirectory;
    if (!uncertainDirty_ && !repairOverflow_ && pendingRepairPaths_.size() == 1) {
        if (DirectoryNode* cached = findIndexedDirectory(pendingRepairPaths_.front())) {
            target = cached;
        }
    }
    if (target && startSubtreeScan(target)) {
        pendingRepairPaths_.clear();
        return RefreshSchedulerTimerResult::Redraw;
    }

    scanStatus = L"Could not start automatic refresh; retrying after cooldown.";
    cooldownDeadline_ = 0;
    EnterCooldown(timerWindow, now);
    return RefreshSchedulerTimerResult::RedrawDirty;
}

ULONGLONG RefreshScheduler::Now()
{
    return GetTickCount64();
}

std::wstring RefreshScheduler::FormatSeconds(ULONGLONG milliseconds)
{
    const ULONGLONG seconds = (milliseconds + 999) / 1000;
    wchar_t buffer[32];
    swprintf_s(buffer, L"%llus", seconds);
    return buffer;
}

size_t RefreshScheduler::WatcherBatchPressure(const WatcherEventBatch& batch)
{
    size_t pressure = batch.events.size();
    if (batch.overflow || batch.malformed || batch.runtimeFailure) {
        ++pressure;
    }
    return pressure == 0 ? 1 : pressure;
}

void RefreshScheduler::KillTimer(HWND timerWindow) const
{
    if (timerWindow) {
        ::KillTimer(timerWindow, kRefreshSchedulerTimerId);
    }
}

void RefreshScheduler::ScheduleTimer(HWND timerWindow, ULONGLONG now) const
{
    if (!timerWindow || quietUntilTick_ == 0) {
        return;
    }

    ULONGLONG delay = quietUntilTick_ > now ? quietUntilTick_ - now : 1;
    if (delay > USER_TIMER_MAXIMUM) {
        delay = USER_TIMER_MAXIMUM;
    }
    ::SetTimer(timerWindow, kRefreshSchedulerTimerId, static_cast<UINT>(delay), NULL);
}

void RefreshScheduler::PruneEventTicks(ULONGLONG now)
{
    while (!eventTicks_.empty() && now - eventTicks_.front() > kSchedulerWindowMilliseconds) {
        eventTicks_.pop_front();
    }
}

size_t RefreshScheduler::AddEventPressure(size_t eventPressure, ULONGLONG now)
{
    PruneEventTicks(now);
    const size_t cappedPressure =
        eventPressure > kSchedulerStormEventThreshold + 1 ? kSchedulerStormEventThreshold + 1 : eventPressure;
    for (size_t index = 0; index < cappedPressure; ++index) {
        eventTicks_.push_back(now);
    }
    PruneEventTicks(now);
    return eventTicks_.size();
}

void RefreshScheduler::EnterCooldown(HWND timerWindow, ULONGLONG now)
{
    if (state_ != RefreshSchedulerState::Cooldown || !cooldownDeadline_) {
        cooldownDeadline_ = now + kMaxCooldownMilliseconds;
    }
    state_ = RefreshSchedulerState::Cooldown;
    eventTicks_.clear();
    MarkUncertainDirty();
    const auto next = (std::min)(now + kSchedulerCooldownMilliseconds, cooldownDeadline_);
    if (quietUntilTick_ != next) {
        quietUntilTick_ = next;
        ScheduleTimer(timerWindow, now);
    }
}

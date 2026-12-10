#include "RefreshScheduler.h"

#include "DirectoryModel.h"
#include "PathUtils.h"

namespace {
const UINT_PTR kRefreshSchedulerTimerId = 1;
const ULONGLONG kSchedulerWindowMilliseconds = 10000;
const size_t kSchedulerStormEventThreshold = 20;
const ULONGLONG kSchedulerPendingQuietMilliseconds = 2000;
const ULONGLONG kSchedulerFirstCooldownMilliseconds = 30000;
const ULONGLONG kSchedulerSecondCooldownMilliseconds = 120000;
const size_t kMaxPartialRepairsPerCycle = 1;
} // namespace

RefreshScheduler::RefreshScheduler()
    : state_(RefreshSchedulerState::Idle)
    , dirtyGeneration_(0)
    , cooldownLevel_(0)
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
    case RefreshSchedulerState::Suppressed:
        return L"refresh: suppressed; press F5";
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

bool RefreshScheduler::AccountWatcherBatch(const WatcherEventBatch& batch, bool isScanning, HWND timerWindow)
{
    const ULONGLONG now = Now();
    ++dirtyGeneration_;

    if (state_ == RefreshSchedulerState::Suppressed) {
        return false;
    }

    const size_t rollingEventCount = AddEventPressure(WatcherBatchPressure(batch), now);
    if (rollingEventCount > kSchedulerStormEventThreshold) {
        EnterCooldown(timerWindow, now);
        return false;
    }

    if (state_ == RefreshSchedulerState::Cooldown) {
        ExtendCooldown(timerWindow, now);
        return false;
    }

    EnterPending(timerWindow, now, isScanning);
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
    case RefreshSchedulerState::Suppressed:
        return false;
    }

    return false;
}

void RefreshScheduler::NoteCheapRepairCompleted(HWND timerWindow)
{
    if (state_ == RefreshSchedulerState::Pending) {
        state_ = RefreshSchedulerState::Idle;
        quietUntilTick_ = 0;
        pendingRepairPaths_.clear();
        KillTimer(timerWindow);
    }
}

void RefreshScheduler::NoteSubtreeRefreshPublished(HWND timerWindow)
{
    if (state_ != RefreshSchedulerState::Refreshing) {
        return;
    }

    const ULONGLONG now = Now();
    if (!pendingRepairPaths_.empty() && !uncertainDirty_ && !repairOverflow_) {
        state_ = RefreshSchedulerState::Pending;
        quietUntilTick_ = now + kSchedulerPendingQuietMilliseconds;
        ScheduleTimer(timerWindow, now);
        return;
    }

    state_ = RefreshSchedulerState::Idle;
    quietUntilTick_ = 0;
    KillTimer(timerWindow);
}

void RefreshScheduler::NoteScanStarted(bool watchEnabled, HWND timerWindow)
{
    if (!watchEnabled || state_ == RefreshSchedulerState::Suppressed) {
        return;
    }

    state_ = RefreshSchedulerState::Refreshing;
    quietUntilTick_ = 0;
    KillTimer(timerWindow);
}

void RefreshScheduler::NotePartialRefreshFailed(HWND timerWindow)
{
    state_ = RefreshSchedulerState::Idle;
    quietUntilTick_ = 0;
    KillTimer(timerWindow);
}

void RefreshScheduler::ResetAfterFullPublish(HWND timerWindow)
{
    state_ = RefreshSchedulerState::Idle;
    eventTicks_.clear();
    pendingRepairPaths_.clear();
    dirtyGeneration_ = 0;
    cooldownLevel_ = 0;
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

    if (state_ == RefreshSchedulerState::Pending || state_ == RefreshSchedulerState::Refreshing) {
        if (state_ == RefreshSchedulerState::Refreshing && isScanning) {
            quietUntilTick_ = now + kSchedulerPendingQuietMilliseconds;
            ScheduleTimer(timerWindow, now);
            return RefreshSchedulerTimerResult::None;
        }

        if (state_ == RefreshSchedulerState::Pending &&
            TryStartPendingPartialRefresh(isScanning, rootDirectory, findIndexedDirectory, startSubtreeScan,
                                          scanStatus)) {
            return RefreshSchedulerTimerResult::Redraw;
        }

        state_ = RefreshSchedulerState::Idle;
        quietUntilTick_ = 0;
        if (scanStatus.empty()) {
            scanStatus = L"Filesystem changes detected.";
        }
        KillTimer(timerWindow);
        return RefreshSchedulerTimerResult::RedrawDirty;
    }

    if (state_ == RefreshSchedulerState::Cooldown) {
        state_ = RefreshSchedulerState::Idle;
        quietUntilTick_ = 0;
        scanStatus = L"Refresh cooldown ended; press F5 to rescan.";
        KillTimer(timerWindow);
        return RefreshSchedulerTimerResult::RedrawDirty;
    }

    return RefreshSchedulerTimerResult::None;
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

ULONGLONG RefreshScheduler::CurrentCooldownMilliseconds() const
{
    return cooldownLevel_ <= 1 ? kSchedulerFirstCooldownMilliseconds : kSchedulerSecondCooldownMilliseconds;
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

void RefreshScheduler::EnterSuppression(HWND timerWindow)
{
    state_ = RefreshSchedulerState::Suppressed;
    eventTicks_.clear();
    pendingRepairPaths_.clear();
    quietUntilTick_ = 0;
    uncertainDirty_ = true;
    repairOverflow_ = false;
    KillTimer(timerWindow);
}

void RefreshScheduler::EnterCooldown(HWND timerWindow, ULONGLONG now)
{
    if (cooldownLevel_ >= 2) {
        EnterSuppression(timerWindow);
        return;
    }

    ++cooldownLevel_;
    state_ = RefreshSchedulerState::Cooldown;
    eventTicks_.clear();
    pendingRepairPaths_.clear();
    quietUntilTick_ = now + CurrentCooldownMilliseconds();
    uncertainDirty_ = true;
    ScheduleTimer(timerWindow, now);
}

void RefreshScheduler::ExtendCooldown(HWND timerWindow, ULONGLONG now)
{
    quietUntilTick_ = now + CurrentCooldownMilliseconds();
    ScheduleTimer(timerWindow, now);
}

void RefreshScheduler::EnterPending(HWND timerWindow, ULONGLONG now, bool isScanning)
{
    if (state_ == RefreshSchedulerState::Suppressed || state_ == RefreshSchedulerState::Cooldown) {
        return;
    }

    state_ = isScanning ? RefreshSchedulerState::Refreshing : RefreshSchedulerState::Pending;
    quietUntilTick_ = now + kSchedulerPendingQuietMilliseconds;
    ScheduleTimer(timerWindow, now);
}

bool RefreshScheduler::TryStartPendingPartialRefresh(
    bool isScanning,
    DirectoryNode* rootDirectory,
    const std::function<DirectoryNode*(const std::wstring&)>& findIndexedDirectory,
    const std::function<bool(DirectoryNode*)>& startSubtreeScan,
    std::wstring& scanStatus)
{
    if (isScanning || state_ != RefreshSchedulerState::Pending) {
        return false;
    }

    if (uncertainDirty_ || repairOverflow_) {
        pendingRepairPaths_.clear();
        scanStatus = repairOverflow_ ? L"Too many dirty directories; press F5 to rescan."
                                     : L"Filesystem changes uncertain; press F5 to rescan.";
        return false;
    }

    std::vector<DirectoryNode*> repairTargets;
    for (std::vector<std::wstring>::const_iterator path = pendingRepairPaths_.begin();
         path != pendingRepairPaths_.end(); ++path) {
        DirectoryNode* target = findIndexedDirectory(*path);
        if (!target || target == rootDirectory) {
            MarkUncertainDirty();
            scanStatus = L"Filesystem changes uncertain; press F5 to rescan.";
            return false;
        }

        repairTargets.push_back(target);
    }

    if (repairTargets.empty()) {
        return false;
    }
    if (repairTargets.size() > kMaxPartialRepairsPerCycle) {
        pendingRepairPaths_.clear();
        repairOverflow_ = true;
        scanStatus = L"Too many dirty directories; press F5 to rescan.";
        return false;
    }

    DirectoryNode* target = repairTargets.front();
    pendingRepairPaths_.clear();
    if (startSubtreeScan(target)) {
        return true;
    }

    MarkUncertainDirty();
    scanStatus = L"Could not start partial refresh; press F5 to rescan.";
    return false;
}

/**********************************************************
FILE:	main.cpp
AUTHOR:	Marco Borgna borgna.marco@gmail.com
DATE:	August 2001

note:

Windows message loop and obj creation

***********************************************************
Copyright (c) 2001/2009, Marco Borgna (mailto:borgna.marco@gmail.com)
*/

#include <windows.h>
#include <shellapi.h>
#include <GL/gl.h>
#include <GL/glu.h>

#include <commctrl.h>
#include <stdio.h>
#include <math.h>
#include "CommandLineOptions.h"
#include "DirectoryModel.h"
#include "DirectoryNode.h"
#include "DirectoryScanner.h"
#include "OpenGLRadialRenderer.h"
#include "PathUtils.h"
#include "RadialLayout.h"
#include "ScanCoordinator.h"
#include "TreePieApp.h"
#include "Utf8.h"
#include "resource.h"
#include "main.h"        // Classi di winmain
#include "OpenfileBox.h" // Classi di winmain
#include "WatchCoordinator.h"
#include "Watcher.h"

#include <deque>
#include <filesystem>
#include <memory>
#include <vector>

bool DrawSplash();

/* Windows globals, defines, and prototypes */
WCHAR szAppName[] = L"TreePie";

#define SWAPBUFFERS SwapBuffers(g_app.window.hDC)
#define BLACK_INDEX 0
#define WHITE_INDEX 1

#define RED_INDEX 13
#define GREEN_INDEX 14
#define BLUE_INDEX 16
#define WIDTH 600
#define HEIGHT 400
#define WM_COMPLETE (WM_USER + 0)
#define WM_WATCHER_BATCH (WM_USER + 3)
#define TIMER_REFRESH_SCHEDULER 1

LRESULT CALLBACK MainWndProc(HWND, UINT, WPARAM, LPARAM);
BOOL bSetupPixelFormat(HDC);

#define GLOBE 1
#define FIND 2
#define WM_SHELLNOTIFY WM_USER + 2

GLvoid resize(GLsizei, GLsizei, GLsizei, GLsizei);
GLvoid initializeGL();
GLvoid drawScene(GLvoid);
DWORD WINAPI createObjects(LPVOID);

void mb_log(const char*);

namespace {
DirectoryNode* RootDirectory();
void RebuildDirectoryPathIndex();
bool StartSubtreeScan(DirectoryNode* targetDirectory);
bool ApplyKnownDirectoryDelete(DirectoryNode* targetDirectory, const std::wstring& status, bool redraw);
} // namespace

TreePieApp g_app;

namespace {
const ULONGLONG kSchedulerWindowMilliseconds = 10000;
const size_t kSchedulerStormEventThreshold = 20;
const ULONGLONG kSchedulerPendingQuietMilliseconds = 2000;
const ULONGLONG kSchedulerFirstCooldownMilliseconds = 30000;
const ULONGLONG kSchedulerSecondCooldownMilliseconds = 120000;
const size_t kMaxPartialRepairsPerCycle = 1;

void SetWatchMode(bool enabled)
{
    g_app.watchCoordinator.SetEnabled(enabled);
}

bool IsWatchEnabled()
{
    return g_app.watchCoordinator.IsEnabled();
}

void SetWatcherStatus(WatcherStatus status)
{
    g_app.watchCoordinator.SetStatus(status);
}

std::wstring WatcherStatusText()
{
    return g_app.watchCoordinator.StatusText();
}

void AppendStatusPart(std::wstring& status, const std::wstring& part)
{
    if (part.empty()) {
        return;
    }

    status += L" - ";
    status += part;
}

ULONGLONG SchedulerNow()
{
    return GetTickCount64();
}

std::wstring FormatSeconds(ULONGLONG milliseconds)
{
    const ULONGLONG seconds = (milliseconds + 999) / 1000;
    wchar_t buffer[32];
    swprintf_s(buffer, L"%llus", seconds);
    return buffer;
}

void KillRefreshSchedulerTimer()
{
    if (g_app.window.hWnd) {
        KillTimer(g_app.window.hWnd, TIMER_REFRESH_SCHEDULER);
    }
}

void ScheduleRefreshSchedulerTimer(ULONGLONG now)
{
    if (!g_app.window.hWnd || g_app.refreshScheduler.quietUntilTick == 0) {
        return;
    }

    ULONGLONG delay = g_app.refreshScheduler.quietUntilTick > now ? g_app.refreshScheduler.quietUntilTick - now : 1;
    if (delay > USER_TIMER_MAXIMUM) {
        delay = USER_TIMER_MAXIMUM;
    }
    SetTimer(g_app.window.hWnd, TIMER_REFRESH_SCHEDULER, static_cast<UINT>(delay), NULL);
}

ULONGLONG CurrentCooldownMilliseconds()
{
    return g_app.refreshScheduler.cooldownLevel <= 1 ? kSchedulerFirstCooldownMilliseconds
                                                 : kSchedulerSecondCooldownMilliseconds;
}

std::wstring SchedulerStatusText()
{
    const ULONGLONG now = SchedulerNow();
    switch (g_app.refreshScheduler.state) {
    case RefreshSchedulerState::Idle:
        return std::wstring();
    case RefreshSchedulerState::Pending:
        return L"refresh: pending";
    case RefreshSchedulerState::Refreshing:
        return L"refresh: scanning";
    case RefreshSchedulerState::Cooldown:
        if (g_app.refreshScheduler.quietUntilTick > now) {
            return L"refresh: cooldown " + FormatSeconds(g_app.refreshScheduler.quietUntilTick - now);
        }
        return L"refresh: cooldown";
    case RefreshSchedulerState::Suppressed:
        return L"refresh: suppressed; press F5";
    }

    return std::wstring();
}

bool IsScanning()
{
    return g_app.scanCoordinator.IsScanning();
}

DirectoryNode* RootDirectory()
{
    return g_app.directoryModel.Root();
}

void RebuildDirectoryPathIndex()
{
    g_app.directoryModel.RebuildPathIndex();
}

bool IsSameOrDescendantPath(const std::wstring& pathKey, const std::wstring& ancestorKey)
{
    return DirectoryModel::IsSameOrDescendantPath(pathKey, ancestorKey);
}

bool IsInsideActiveRoot(const std::wstring& path)
{
    return g_app.directoryModel.IsInsideActiveRoot(path);
}

DirectoryNode* FindIndexedDirectory(const std::wstring& path)
{
    return g_app.directoryModel.FindIndexedDirectory(path);
}

DirectoryNode* FindNearestIndexedDirectory(const std::wstring& path)
{
    return g_app.directoryModel.FindNearestIndexedDirectory(path);
}

bool IsNodeInSubtree(DirectoryNode* node, DirectoryNode* subtreeRoot)
{
    return DirectoryModel::IsNodeInSubtree(node, subtreeRoot);
}

std::wstring ParentDirectoryPath(const std::wstring& path)
{
    const std::filesystem::path parent = std::filesystem::path(NormalizeRootPath(path)).parent_path();
    return parent.empty() ? std::wstring() : NormalizeRootPath(parent.wstring());
}

std::wstring LeafName(const std::wstring& path)
{
    return std::filesystem::path(NormalizeRootPath(path)).filename().wstring();
}

DirectoryNode* CommonKnownAncestor(DirectoryNode* left, DirectoryNode* right)
{
    for (DirectoryNode* candidate = left; candidate; candidate = candidate->Parent()) {
        if (IsNodeInSubtree(right, candidate)) {
            return candidate;
        }
    }

    return 0;
}

void RefreshAggregateDirtyState()
{
    g_app.directoryModel.RefreshAggregateDirtyState();
}

void MarkDirectoryDirectDirty(DirectoryNode* directory)
{
    g_app.directoryModel.MarkDirectoryDirectDirty(directory);
}

bool MarkNearestDirectoryDirtyFromPath(const std::wstring& path)
{
    return g_app.directoryModel.MarkNearestDirectoryDirtyFromPath(path);
}

void ClearDirtySubtree(DirectoryNode* directory)
{
    g_app.directoryModel.ClearDirtySubtree(directory);
}

void ClearAllDirtyState()
{
    g_app.directoryModel.ClearAllDirtyState();
}

void MarkRootDirectoryDirty()
{
    g_app.directoryModel.MarkRootDirectoryDirty();
}

void MarkSchedulerUncertainDirty()
{
    g_app.refreshScheduler.uncertainDirty = true;
    g_app.refreshScheduler.pendingRepairPaths.clear();
}

bool TreeHasDirtyState()
{
    return g_app.directoryModel.TreeHasDirtyState();
}

bool QueuePartialRepairCandidate(DirectoryNode* directory)
{
    if (!directory || directory == RootDirectory() || g_app.refreshScheduler.uncertainDirty ||
        g_app.refreshScheduler.repairOverflow) {
        return false;
    }

    const std::wstring candidateKey = DirectoryIndexKey(directory->FullPath());
    for (std::vector<std::wstring>::const_iterator existing = g_app.refreshScheduler.pendingRepairPaths.begin();
         existing != g_app.refreshScheduler.pendingRepairPaths.end(); ++existing) {
        if (IsSameOrDescendantPath(candidateKey, *existing)) {
            return true;
        }
    }

    for (std::vector<std::wstring>::iterator existing = g_app.refreshScheduler.pendingRepairPaths.begin();
         existing != g_app.refreshScheduler.pendingRepairPaths.end();) {
        if (IsSameOrDescendantPath(*existing, candidateKey)) {
            existing = g_app.refreshScheduler.pendingRepairPaths.erase(existing);
        } else {
            ++existing;
        }
    }

    if (g_app.refreshScheduler.pendingRepairPaths.size() >= kMaxPartialRepairsPerCycle) {
        g_app.refreshScheduler.pendingRepairPaths.clear();
        g_app.refreshScheduler.repairOverflow = true;
        return false;
    }

    g_app.refreshScheduler.pendingRepairPaths.push_back(candidateKey);
    return true;
}

void PruneSchedulerEventTicks(ULONGLONG now)
{
    while (!g_app.refreshScheduler.eventTicks.empty() &&
           now - g_app.refreshScheduler.eventTicks.front() > kSchedulerWindowMilliseconds) {
        g_app.refreshScheduler.eventTicks.pop_front();
    }
}

size_t WatcherBatchPressure(const WatcherEventBatch& batch)
{
    size_t pressure = batch.events.size();
    if (batch.overflow || batch.malformed || batch.runtimeFailure) {
        ++pressure;
    }
    return pressure == 0 ? 1 : pressure;
}

size_t AddSchedulerEventPressure(size_t eventPressure, ULONGLONG now)
{
    PruneSchedulerEventTicks(now);
    const size_t cappedPressure =
        eventPressure > kSchedulerStormEventThreshold + 1 ? kSchedulerStormEventThreshold + 1 : eventPressure;
    for (size_t index = 0; index < cappedPressure; ++index) {
        g_app.refreshScheduler.eventTicks.push_back(now);
    }
    PruneSchedulerEventTicks(now);
    return g_app.refreshScheduler.eventTicks.size();
}

void EnterSchedulerSuppression(const std::wstring& reason)
{
    g_app.refreshScheduler.state = RefreshSchedulerState::Suppressed;
    g_app.refreshScheduler.eventTicks.clear();
    g_app.refreshScheduler.pendingRepairPaths.clear();
    g_app.refreshScheduler.quietUntilTick = 0;
    g_app.refreshScheduler.uncertainDirty = true;
    g_app.refreshScheduler.repairOverflow = false;
    g_app.refreshScheduler.suppressionReason = reason;
    SetWatcherStatus(WatcherStatus::Suppressed);
    g_app.scanStatus = reason.empty() ? L"Auto refresh paused; press F5 to rescan." : reason;
    KillRefreshSchedulerTimer();
}

void EnterSchedulerCooldown(ULONGLONG now)
{
    if (g_app.refreshScheduler.cooldownLevel >= 2) {
        EnterSchedulerSuppression(L"Auto refresh paused after repeated filesystem churn; press F5 to rescan.");
        return;
    }

    ++g_app.refreshScheduler.cooldownLevel;
    g_app.refreshScheduler.state = RefreshSchedulerState::Cooldown;
    g_app.refreshScheduler.eventTicks.clear();
    g_app.refreshScheduler.pendingRepairPaths.clear();
    g_app.refreshScheduler.quietUntilTick = now + CurrentCooldownMilliseconds();
    g_app.refreshScheduler.uncertainDirty = true;
    SetWatcherStatus(WatcherStatus::Cooldown);
    g_app.scanStatus = L"Filesystem churn detected; refresh cooldown active.";
    ScheduleRefreshSchedulerTimer(now);
}

void ExtendSchedulerCooldown(ULONGLONG now)
{
    g_app.refreshScheduler.quietUntilTick = now + CurrentCooldownMilliseconds();
    SetWatcherStatus(WatcherStatus::Cooldown);
    ScheduleRefreshSchedulerTimer(now);
}

void EnterSchedulerPending(ULONGLONG now)
{
    if (g_app.refreshScheduler.state == RefreshSchedulerState::Suppressed ||
        g_app.refreshScheduler.state == RefreshSchedulerState::Cooldown) {
        return;
    }

    g_app.refreshScheduler.state = IsScanning() ? RefreshSchedulerState::Refreshing : RefreshSchedulerState::Pending;
    g_app.refreshScheduler.quietUntilTick = now + kSchedulerPendingQuietMilliseconds;
    SetWatcherStatus(WatcherStatus::Dirty);
    ScheduleRefreshSchedulerTimer(now);
}

bool AccountWatcherBatchForScheduler(const WatcherEventBatch& batch)
{
    const ULONGLONG now = SchedulerNow();
    ++g_app.refreshScheduler.dirtyGeneration;

    if (g_app.refreshScheduler.state == RefreshSchedulerState::Suppressed) {
        SetWatcherStatus(WatcherStatus::Suppressed);
        return false;
    }

    const size_t rollingEventCount = AddSchedulerEventPressure(WatcherBatchPressure(batch), now);
    if (rollingEventCount > kSchedulerStormEventThreshold) {
        EnterSchedulerCooldown(now);
        return false;
    }

    if (g_app.refreshScheduler.state == RefreshSchedulerState::Cooldown) {
        ExtendSchedulerCooldown(now);
        return false;
    }

    EnterSchedulerPending(now);
    return true;
}

bool TryStartPendingPartialRefresh()
{
    if (IsScanning() || g_app.refreshScheduler.state != RefreshSchedulerState::Pending) {
        return false;
    }

    if (g_app.refreshScheduler.uncertainDirty || g_app.refreshScheduler.repairOverflow) {
        g_app.refreshScheduler.pendingRepairPaths.clear();
        g_app.scanStatus = g_app.refreshScheduler.repairOverflow ? L"Too many dirty directories; press F5 to rescan."
                                                         : L"Filesystem changes uncertain; press F5 to rescan.";
        return false;
    }

    std::vector<DirectoryNode*> repairTargets;
    for (std::vector<std::wstring>::const_iterator path = g_app.refreshScheduler.pendingRepairPaths.begin();
         path != g_app.refreshScheduler.pendingRepairPaths.end(); ++path) {
        DirectoryNode* target = FindIndexedDirectory(*path);
        if (!target || target == RootDirectory()) {
            MarkSchedulerUncertainDirty();
            g_app.scanStatus = L"Filesystem changes uncertain; press F5 to rescan.";
            return false;
        }

        repairTargets.push_back(target);
    }

    if (repairTargets.empty()) {
        return false;
    }
    if (repairTargets.size() > kMaxPartialRepairsPerCycle) {
        g_app.refreshScheduler.pendingRepairPaths.clear();
        g_app.refreshScheduler.repairOverflow = true;
        g_app.scanStatus = L"Too many dirty directories; press F5 to rescan.";
        return false;
    }

    DirectoryNode* target = repairTargets.front();
    g_app.refreshScheduler.pendingRepairPaths.clear();
    if (StartSubtreeScan(target)) {
        return true;
    }

    MarkSchedulerUncertainDirty();
    g_app.scanStatus = L"Could not start partial refresh; press F5 to rescan.";
    return false;
}

void ResetRefreshSchedulerAfterFullPublish()
{
    g_app.refreshScheduler.state = RefreshSchedulerState::Idle;
    g_app.refreshScheduler.eventTicks.clear();
    g_app.refreshScheduler.pendingRepairPaths.clear();
    g_app.refreshScheduler.dirtyGeneration = 0;
    g_app.refreshScheduler.cooldownLevel = 0;
    g_app.refreshScheduler.quietUntilTick = 0;
    g_app.refreshScheduler.uncertainDirty = false;
    g_app.refreshScheduler.repairOverflow = false;
    g_app.refreshScheduler.suppressionReason.clear();
    KillRefreshSchedulerTimer();
}

void NoteScanStartedForScheduler()
{
    if (!IsWatchEnabled() || g_app.refreshScheduler.state == RefreshSchedulerState::Suppressed) {
        return;
    }

    g_app.refreshScheduler.state = RefreshSchedulerState::Refreshing;
    g_app.refreshScheduler.quietUntilTick = 0;
    KillRefreshSchedulerTimer();
}

void HandleRefreshSchedulerTimer()
{
    const ULONGLONG now = SchedulerNow();
    if (g_app.refreshScheduler.quietUntilTick != 0 && now < g_app.refreshScheduler.quietUntilTick) {
        ScheduleRefreshSchedulerTimer(now);
        return;
    }

    if (g_app.refreshScheduler.state == RefreshSchedulerState::Pending ||
        g_app.refreshScheduler.state == RefreshSchedulerState::Refreshing) {
        if (g_app.refreshScheduler.state == RefreshSchedulerState::Refreshing && IsScanning()) {
            g_app.refreshScheduler.quietUntilTick = now + kSchedulerPendingQuietMilliseconds;
            ScheduleRefreshSchedulerTimer(now);
            return;
        }

        if (g_app.refreshScheduler.state == RefreshSchedulerState::Pending && TryStartPendingPartialRefresh()) {
            drawScene();
            return;
        }

        g_app.refreshScheduler.state = RefreshSchedulerState::Idle;
        g_app.refreshScheduler.quietUntilTick = 0;
        SetWatcherStatus(WatcherStatus::Dirty);
        if (g_app.scanStatus.empty()) {
            g_app.scanStatus = L"Filesystem changes detected.";
        }
        KillRefreshSchedulerTimer();
        drawScene();
        return;
    }

    if (g_app.refreshScheduler.state == RefreshSchedulerState::Cooldown) {
        g_app.refreshScheduler.state = RefreshSchedulerState::Idle;
        g_app.refreshScheduler.quietUntilTick = 0;
        SetWatcherStatus(WatcherStatus::Dirty);
        g_app.scanStatus = L"Refresh cooldown ended; press F5 to rescan.";
        KillRefreshSchedulerTimer();
        drawScene();
    }
}

bool SchedulerAllowsKnownDeleteRepair()
{
    if (IsScanning()) {
        return false;
    }

    switch (g_app.refreshScheduler.state) {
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

bool IsWatcherRenameAction(DWORD action)
{
    return action == FILE_ACTION_RENAMED_OLD_NAME || action == FILE_ACTION_RENAMED_NEW_NAME;
}

bool QueuePartialRepairCandidateForWatcherEvent(const WatcherEventRecord& event, const std::wstring& eventPath)
{
    if (event.relativePath.empty() || IsWatcherRenameAction(event.action)) {
        MarkSchedulerUncertainDirty();
        return false;
    }

    DirectoryNode* indexedDirectory = FindIndexedDirectory(eventPath);
    if (event.action == FILE_ACTION_REMOVED && indexedDirectory) {
        MarkSchedulerUncertainDirty();
        return false;
    }

    DirectoryNode* repairTarget = FindNearestIndexedDirectory(eventPath);
    if (!repairTarget || repairTarget == RootDirectory()) {
        MarkSchedulerUncertainDirty();
        return false;
    }

    if (!QueuePartialRepairCandidate(repairTarget)) {
        MarkSchedulerUncertainDirty();
        return false;
    }

    return true;
}

void NoteCheapRepairCompleted()
{
    if (g_app.refreshScheduler.state == RefreshSchedulerState::Pending) {
        g_app.refreshScheduler.state = RefreshSchedulerState::Idle;
        g_app.refreshScheduler.quietUntilTick = 0;
        g_app.refreshScheduler.pendingRepairPaths.clear();
        KillRefreshSchedulerTimer();
    }
}

void NoteSubtreeRefreshPublishedForScheduler()
{
    if (g_app.refreshScheduler.state != RefreshSchedulerState::Refreshing) {
        return;
    }

    const ULONGLONG now = SchedulerNow();
    if (!g_app.refreshScheduler.pendingRepairPaths.empty() && !g_app.refreshScheduler.uncertainDirty &&
        !g_app.refreshScheduler.repairOverflow) {
        g_app.refreshScheduler.state = RefreshSchedulerState::Pending;
        g_app.refreshScheduler.quietUntilTick = now + kSchedulerPendingQuietMilliseconds;
        ScheduleRefreshSchedulerTimer(now);
        return;
    }

    g_app.refreshScheduler.state = RefreshSchedulerState::Idle;
    g_app.refreshScheduler.quietUntilTick = 0;
    KillRefreshSchedulerTimer();
}

void StopActiveWatcher()
{
    g_app.watchCoordinator.Stop();
    ResetRefreshSchedulerAfterFullPublish();
}

void StartWatcherForPublishedRoot()
{
    if (!IsWatchEnabled()) {
        StopActiveWatcher();
        return;
    }

    DirectoryNode* root = RootDirectory();
    if (!root) {
        StopActiveWatcher();
        return;
    }

    const std::wstring rootPath = NormalizeRootPath(root->FullPath());
    if (rootPath.empty()) {
        StopActiveWatcher();
        SetWatcherStatus(WatcherStatus::Unavailable);
        g_app.scanStatus = L"Filesystem watch unavailable.";
        return;
    }

    if (!g_app.watchCoordinator.Start(g_app.window.hWnd, WM_WATCHER_BATCH, rootPath)) {
        g_app.scanStatus = L"Filesystem watch unavailable.";
    }
}

std::wstring WatcherEventAbsolutePath(const WatcherEventBatch& batch, const WatcherEventRecord& event)
{
    std::filesystem::path eventPath(batch.rootPath);
    eventPath /= event.relativePath;
    return NormalizeRootPath(eventPath.wstring());
}

struct KnownDirectoryDeleteRepair {
    DirectoryNode* directory;
};

KnownDirectoryDeleteRepair ClassifyKnownDirectoryDeleteRepair(const WatcherEventBatch& batch)
{
    KnownDirectoryDeleteRepair repair = {};
    if (batch.overflow || batch.malformed || batch.runtimeFailure || batch.events.empty()) {
        return repair;
    }

    size_t removedCount = 0;
    std::wstring removedPath;
    for (std::vector<WatcherEventRecord>::const_iterator event = batch.events.begin(); event != batch.events.end();
         ++event) {
        if (event->relativePath.empty()) {
            return KnownDirectoryDeleteRepair();
        }

        if (event->action != FILE_ACTION_REMOVED) {
            return KnownDirectoryDeleteRepair();
        }

        ++removedCount;
        if (removedCount > 1) {
            return KnownDirectoryDeleteRepair();
        }
        removedPath = WatcherEventAbsolutePath(batch, *event);
    }

    DirectoryNode* directory = FindIndexedDirectory(removedPath);
    if (!directory || directory == RootDirectory()) {
        return KnownDirectoryDeleteRepair();
    }

    repair.directory = directory;
    return repair;
}

void HandleWatcherBatch(WatcherEventBatch& batch)
{
    if (!g_app.watchCoordinator.IsCurrentBatch(batch)) {
        return;
    }

    if (batch.runtimeFailure) {
        g_app.watchCoordinator.MarkRuntimeFailure();
        MarkRootDirectoryDirty();
        MarkSchedulerUncertainDirty();
        KillRefreshSchedulerTimer();
        g_app.scanStatus = L"Filesystem watch stopped; press F5 to rescan.";
        drawScene();
        return;
    }

    bool uncertain = batch.overflow || batch.malformed;
    size_t markedCount = 0;
    const KnownDirectoryDeleteRepair knownDelete = ClassifyKnownDirectoryDeleteRepair(batch);
    const bool mapSpecificEvents = AccountWatcherBatchForScheduler(batch);
    if (knownDelete.directory && SchedulerAllowsKnownDeleteRepair()) {
        if (ApplyKnownDirectoryDelete(knownDelete.directory, L"Removed cached deleted directory.", false)) {
            NoteCheapRepairCompleted();
            if (g_app.refreshScheduler.state == RefreshSchedulerState::Cooldown) {
                SetWatcherStatus(WatcherStatus::Cooldown);
            } else {
                SetWatcherStatus(TreeHasDirtyState() ? WatcherStatus::Dirty : WatcherStatus::WatchingActiveRoot);
            }
            drawScene();
            return;
        }

        uncertain = true;
    }

    if (!mapSpecificEvents) {
        MarkRootDirectoryDirty();
        MarkSchedulerUncertainDirty();
        uncertain = true;
        markedCount = 1;
    } else {
        for (std::vector<WatcherEventRecord>::const_iterator event = batch.events.begin(); event != batch.events.end();
             ++event) {
            if (event->relativePath.empty()) {
                MarkRootDirectoryDirty();
                MarkSchedulerUncertainDirty();
                uncertain = true;
                ++markedCount;
                continue;
            }

            const std::wstring eventPath = WatcherEventAbsolutePath(batch, *event);
            if (MarkNearestDirectoryDirtyFromPath(eventPath)) {
                ++markedCount;
            } else {
                MarkRootDirectoryDirty();
                MarkSchedulerUncertainDirty();
                uncertain = true;
                ++markedCount;
            }

            if (!QueuePartialRepairCandidateForWatcherEvent(*event, eventPath)) {
                uncertain = true;
            }
        }

        if (uncertain) {
            MarkRootDirectoryDirty();
        }
    }

    if (markedCount > 0 || uncertain) {
        if (g_app.refreshScheduler.state == RefreshSchedulerState::Suppressed) {
            SetWatcherStatus(WatcherStatus::Suppressed);
            g_app.scanStatus = L"Auto refresh paused; press F5 to rescan.";
        } else if (g_app.refreshScheduler.state == RefreshSchedulerState::Cooldown) {
            SetWatcherStatus(WatcherStatus::Cooldown);
            g_app.scanStatus = L"Filesystem churn detected; refresh cooldown active.";
        } else {
            SetWatcherStatus(WatcherStatus::Dirty);
            g_app.scanStatus =
                uncertain ? L"Filesystem changes uncertain; press F5 to rescan." : L"Filesystem changes detected.";
        }
        drawScene();
    }
}
} // namespace

// double gnStartAngle=0.;
double pi = 3.141592654;

GLuint base;

const double SPLASH_CENTER_X = 14.3851289749145;
const double SPLASH_CENTER_Y = -0.5;
const double SPLASH_CENTER_Z = 2.91845142841339;
const GLfloat SPLASH_ROTATION_DEGREES = -45.0f;

namespace {
bool StartFullScan();
bool StartSubtreeScan(DirectoryNode* targetDirectory);

void SupersedeActiveScan()
{
    g_app.scanCoordinator.Supersede();
}

bool StartScanRequest(std::unique_ptr<ScanRequest> request, const std::wstring& status)
{
    if (g_app.window.commandLine.empty()) {
        g_app.scanStatus = L"No folder selected.";
        return false;
    }

    g_app.scanStatus = status;
    g_app.foundDirectory = 0;

    if (!g_app.scanCoordinator.Start(std::move(request), createObjects)) {
        g_app.scanStatus = L"Could not start refresh.";
        return false;
    }

    NoteScanStartedForScheduler();
    return true;
}

bool StartFullScan()
{
    std::unique_ptr<ScanRequest> request(new ScanRequest());
    request->kind = ScanRequestKind::FullRoot;
    request->rootPath = NormalizeRootPath(g_app.window.commandLine);
    request->targetPath = request->rootPath;
    request->targetParentPath.clear();
    request->displayName = request->rootPath;
    request->oldTargetSize = RootDirectory() ? RootDirectory()->Size() : 0;
    g_app.window.commandLine = request->rootPath;

    return StartScanRequest(std::move(request), L"Scanning...");
}

bool StartSubtreeScan(DirectoryNode* targetDirectory)
{
    if (!targetDirectory) {
        return false;
    }

    if (targetDirectory == RootDirectory()) {
        return StartFullScan();
    }

    DirectoryNode* parent = targetDirectory->Parent();
    if (!parent) {
        return StartFullScan();
    }

    std::unique_ptr<ScanRequest> request(new ScanRequest());
    request->kind = ScanRequestKind::Subtree;
    request->rootPath = NormalizeRootPath(g_app.window.commandLine);
    request->targetPath = NormalizeRootPath(targetDirectory->FullPath());
    request->targetParentPath = NormalizeRootPath(parent->FullPath());
    request->displayName = targetDirectory->Name();
    request->oldTargetSize = targetDirectory->Size();

    return StartScanRequest(std::move(request), L"Refreshing subtree...");
}

bool StartSubtreeScanFromPath(const std::wstring& path)
{
    DirectoryNode* targetDirectory = FindNearestIndexedDirectory(path);
    if (!targetDirectory) {
        return StartFullScan();
    }

    return StartSubtreeScan(targetDirectory);
}

bool ApplyKnownDirectoryDelete(DirectoryNode* targetDirectory,
                               const std::wstring& status = L"Removed cached directory.",
                               bool redraw = true)
{
    if (!targetDirectory) {
        return false;
    }

    SupersedeActiveScan();

    DirectoryNode* root = RootDirectory();
    if (targetDirectory == root) {
        return StartFullScan();
    }

    DirectoryNode* parent = targetDirectory->Parent();
    if (!parent) {
        return StartFullScan();
    }

    if (IsNodeInSubtree(g_app.currentDirectory, targetDirectory)) {
        g_app.currentDirectory = parent;
    }
    if (IsNodeInSubtree(g_app.foundDirectory, targetDirectory)) {
        g_app.foundDirectory = 0;
    }

    const INT64 removedSize = targetDirectory->Size();
    parent->PropagateSizeDelta(-removedSize);
    if (!parent->RemoveChild(targetDirectory)) {
        return StartFullScan();
    }

    parent->SortChildrenBySize();
    RebuildDirectoryPathIndex();
    RefreshAggregateDirtyState();
    g_app.scanStatus = status;
    if (redraw) {
        drawScene();
    }
    return true;
}

bool ApplyKnownDirectoryDeleteFromPath(const std::wstring& path)
{
    DirectoryNode* targetDirectory = FindIndexedDirectory(path);
    if (!targetDirectory) {
        return StartFullScan();
    }

    return ApplyKnownDirectoryDelete(targetDirectory);
}

void PublishScanResult(ScanResult& result)
{
    if (result.kind == ScanRequestKind::Subtree) {
        if (result.targetMissing || !result.root) {
            DirectoryNode* target = FindIndexedDirectory(result.targetPath);
            if (target && target != RootDirectory()) {
                ApplyKnownDirectoryDelete(target, L"Removed missing refreshed directory.", false);
                NoteSubtreeRefreshPublishedForScheduler();
                drawScene();
            } else {
                if (!MarkNearestDirectoryDirtyFromPath(result.targetPath)) {
                    MarkRootDirectoryDirty();
                }
                MarkSchedulerUncertainDirty();
                g_app.refreshScheduler.state = RefreshSchedulerState::Idle;
                g_app.refreshScheduler.quietUntilTick = 0;
                KillRefreshSchedulerTimer();
                SetWatcherStatus(WatcherStatus::Dirty);
                g_app.scanStatus = L"Partial refresh failed; press F5 to rescan.";
            }
            return;
        }

        DirectoryNode* target = FindIndexedDirectory(result.targetPath);
        DirectoryNode* parent = FindIndexedDirectory(result.targetParentPath);
        if (!target || !parent) {
            StartFullScan();
            return;
        }

        const bool currentWasInsideTarget = IsNodeInSubtree(g_app.currentDirectory, target);
        const bool foundWasInsideTarget = IsNodeInSubtree(g_app.foundDirectory, target);
        DirectoryNode* replacement = parent->ReplaceChild(target, std::move(result.root));
        if (!replacement) {
            StartFullScan();
            return;
        }

        const INT64 sizeDelta = replacement->Size() - result.oldTargetSize;
        parent->PropagateSizeDelta(sizeDelta);
        parent->SortChildrenBySize();

        if (currentWasInsideTarget) {
            g_app.currentDirectory = replacement;
        }
        if (foundWasInsideTarget) {
            g_app.foundDirectory = 0;
        }

        RebuildDirectoryPathIndex();
        RefreshAggregateDirtyState();
        g_app.scanStatus = L"Subtree refreshed.";
        NoteSubtreeRefreshPublishedForScheduler();
        return;
    }

    g_app.directoryModel.ReplaceRoot(std::move(result.root));
    g_app.currentDirectory = RootDirectory();
    g_app.foundDirectory = 0;
    ClearAllDirtyState();
    ResetRefreshSchedulerAfterFullPublish();
    g_app.created = true;

    if (!result.status.empty()) {
        g_app.scanStatus = result.status;
    } else if (g_app.scanStatus == L"Scanning...") {
        g_app.scanStatus.clear();
    }

}

std::wstring CurrentStatusText()
{
    DirectoryNode* currentDirectory = g_app.currentDirectory ? g_app.currentDirectory : RootDirectory();
    std::wstring status = L"current root: '";
    if (currentDirectory) {
        status += currentDirectory->FullPath();
    }
    status += L"'";

    AppendStatusPart(status, g_app.scanStatus);
    AppendStatusPart(status, WatcherStatusText());
    AppendStatusPart(status, SchedulerStatusText());

    return status;
}

} // namespace

// NEHE :D
GLvoid BuildFont(GLvoid) // Build Our Bitmap Font
{
    HFONT font;    // Windows Font ID
    HFONT oldfont; // Used For Good House Keeping

    base = glGenLists(96); // Storage For 96 Characters

    font = CreateFontW(-12,                         // Height Of Font
                       0,                           // Width Of Font
                       0,                           // Angle Of Escapement
                       0,                           // Orientation Angle
                       FW_BOLD,                     // Font Weight
                       FALSE,                       // Italic
                       FALSE,                       // Underline
                       FALSE,                       // Strikeout
                       ANSI_CHARSET,                // Character Set Identifier
                       OUT_TT_PRECIS,               // Output Precision
                       CLIP_DEFAULT_PRECIS,         // Clipping Precision
                       ANTIALIASED_QUALITY,         // Output Quality
                       FF_DONTCARE | DEFAULT_PITCH, // Family And Pitch
                       L"Arial");                   // Font Name

    oldfont = (HFONT)SelectObject(g_app.window.hDC, font); // Selects The Font We Want
    wglUseFontBitmaps(g_app.window.hDC, 32, 96, base);     // Builds 96 Characters Starting At Character 32
    SelectObject(g_app.window.hDC, oldfont);               // Selects The Font We Want
    DeleteObject(font);                          // Delete The Font
}

GLvoid KillFont(GLvoid) // Delete The Font List
{
    glDeleteLists(base, 96); // Delete All 96 Characters
}

HFONT CreateTreePieFont()
{
    return CreateFontW(-12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, FF_DONTCARE | DEFAULT_PITCH, L"Arial");
}

int MeasureTextWidth(const char* text)
{
    SIZE size = {0, 0};
    HFONT font = CreateTreePieFont();
    HFONT oldfont = (HFONT)SelectObject(g_app.window.hDC, font);

    const std::wstring wideText = U2W(text);
    GetTextExtentPoint32W(g_app.window.hDC, wideText.c_str(), static_cast<int>(wideText.size()), &size);

    SelectObject(g_app.window.hDC, oldfont);
    DeleteObject(font);
    return size.cx;
}

GLfloat CenteredRasterX(const char* text)
{
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] <= 0) {
        return 0.0f;
    }

    const double textWidth = MeasureTextWidth(text) * g_app.projectionWidth / viewport[2];
    return static_cast<GLfloat>(-textWidth / 2.0);
}

void glPrintCentered(float y, const char* text)
{
    glRasterPos2f(CenteredRasterX(text), y);
    glPrint("%s", text);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    MSG msg;
    WNDCLASSW wndclass = {};
    HICON hLargeIcon;
    HICON hSmallIcon;

    g_app.window.hInst = hInstance;
    hLargeIcon =
        static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_ICON1), IMAGE_ICON, GetSystemMetrics(SM_CXICON),
                                      GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    hSmallIcon =
        static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_ICON1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                      GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    if (!hLargeIcon) {
        hLargeIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_ICON1));
    }
    if (!hSmallIcon) {
        hSmallIcon = hLargeIcon;
    }

    /* Register the frame class */
    wndclass.style = CS_DBLCLKS;
    wndclass.lpfnWndProc = MainWndProc;
    wndclass.cbClsExtra = 0;
    wndclass.cbWndExtra = 0;
    wndclass.hInstance = hInstance;
    wndclass.hIcon = hLargeIcon;
    wndclass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wndclass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wndclass.lpszMenuName = szAppName;
    wndclass.lpszClassName = szAppName;

    if (!RegisterClassW(&wndclass)) {
        return FALSE;
    }

    // creo la finestre
    g_app.window.hWnd = CreateWindowW(szAppName, L"TreePie - http://treepie.sf.net",
                            WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                            WIDTH, HEIGHT, NULL, NULL, hInstance, NULL);

    // win ?
    if (!g_app.window.hWnd) {
        return FALSE;
    }

    SendMessage(g_app.window.hWnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hLargeIcon));
    SendMessage(g_app.window.hWnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmallIcon));

    const StartupRootResult startupRoot = ResolveStartupRoot();
    SetWatchMode(startupRoot.watchEnabled);
    g_app.scanStatus = startupRoot.warning;
    if (!startupRoot.root.empty()) {
        g_app.window.commandLine = startupRoot.root;
    } else if (startupRoot.shouldOpenPicker) {
        CBrowseForFolder sb(g_app.window.hWnd, 0, L"TreePie.sf.net:\n Choose a folder or a drive to scan:");
        sb.SetFlags(BIF_RETURNONLYFSDIRS | BIF_STATUSTEXT);
        sb.SetSelection(std::wstring());
        if (sb.SelectFolder()) {
            g_app.window.commandLine = NormalizeRootPath(sb.GetSelectedFolder());
        } else {
            PostQuitMessage(0);
        }
    }

    /*g_app.window.hStatusWnd = CreateWindow(STATUSCLASSNAME,"",
    WS_CHILD|WS_VISIBLE,0,0,0,0,g_app.window.hWnd,NULL,hInstance,NULL);
    */
    /* show and update main window */
    ShowWindow(g_app.window.hWnd, nCmdShow);
    InitCommonControls();
    UpdateWindow(g_app.window.hWnd);
    // complicate loop to support animation (still not implemented)
    do {
        while (g_app.animate && PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE) == TRUE) {
            if (GetMessage(&msg, NULL, 0, 0)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            } else {
                return TRUE;
            }
        }
        while (!g_app.animate && GetMessage(&msg, NULL, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (g_app.animate && g_app.created) {
            drawScene();
        }
    } while (g_app.animate);
    return 0;
}

void manage_WM_CREATE(HWND hWnd)
{
    RECT rect;
    g_app.window.hDC = GetDC(hWnd);

    if (!bSetupPixelFormat(g_app.window.hDC)) {
        MessageBoxW(NULL, L"bSetupPixelFormat failed!", NULL, MB_OK);
    }
    g_app.window.hRC = wglCreateContext(g_app.window.hDC);
    wglMakeCurrent(g_app.window.hDC, g_app.window.hRC);
    GetClientRect(hWnd, &rect);
    resize(0, 0, rect.right, rect.bottom);
    initializeGL();
}

void manage_WM_COMPLETE(HWND hWnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(wParam);

    std::unique_ptr<ScanResult> result(reinterpret_cast<ScanResult*>(lParam));
    if (!result) {
        return;
    }

    if (!g_app.scanCoordinator.IsCurrentResult(*result)) {
        return;
    }

    g_app.scanCoordinator.CompleteCurrent();
    const bool publishedFullRoot = result->kind == ScanRequestKind::FullRoot;
    PublishScanResult(*result);

    RECT rect;

    GetClientRect(hWnd, &rect);
    resize(0, 0, rect.right, rect.bottom);

    drawScene();

    if (publishedFullRoot) {
        RebuildDirectoryPathIndex();
        if (IsWatchEnabled()) {
            StartWatcherForPublishedRoot();
            drawScene();
        }
    }
}

void manage_WM_WATCHER_BATCH(HWND hWnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(hWnd);
    UNREFERENCED_PARAMETER(wParam);

    std::unique_ptr<WatcherEventBatch> batch(reinterpret_cast<WatcherEventBatch*>(lParam));
    if (!batch) {
        return;
    }

    HandleWatcherBatch(*batch);
}

void manage_WM_SIZE(HWND hWnd, WPARAM wParam, LPARAM lParam)
{
    RECT rect;
    GetClientRect(hWnd, &rect);

    resize(0, 0, rect.right, rect.bottom);

    drawScene();
}

void manage_WM_LBUTTONDOWN(HWND hWnd, WPARAM wParam, LPARAM lParam)
{

    double nAngle, nX, nY, Dummy;
    RECT rect;
    GLdouble mp[16], mw[16];
    GLint vw[4];

    GetClientRect(hWnd, &rect);

    // calcolo nX e ny rispetto al centro
    nX = (double)LOWORD(lParam);
    nY = (double)HIWORD(lParam);

    glGetDoublev(GL_MODELVIEW_MATRIX, mw);
    glGetDoublev(GL_PROJECTION_MATRIX, mp);
    glGetIntegerv(GL_VIEWPORT, vw);

    // punti nella view !
    gluUnProject(nX, nY, 0.0f, mw, mp, vw, &nX, &nY, &Dummy);

    // angolo
    nAngle = 360 - ((atan2(nX, nY) + pi) / (2 * pi)) * 360.0;

    DirectoryNode* icFound;

    g_app.foundDirectory = 0;
    // cerco nella lista distanza e angolo
    if (RadialLayout::FindByPolar(*g_app.currentDirectory, sqrt(nX * nX + nY * nY), nAngle, &icFound) >= 0) {
        gluUnProject(0., 30., 0.0f, mw, mp, vw, &nX, &nY, &Dummy);

        g_app.foundDirectory = icFound;

        drawScene();
    } else {
        /*	char sbuffer[2000];
        sprintf(sbuffer,"%f %f nAngle %f %s ",nX,nY,nAngle," ok");
        SendMessage(g_app.window.hStatusWnd, SB_SETTEXT, (WPARAM) 0,(LPARAM) sbuffer);*/
    }
}

void startup()
{
    glClearColor(0.4f, 0.4f, 0.9f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glPushMatrix();
    glPushMatrix();
    glScalef(0.09f, 0.09f, 0.09f);
    glRotatef(SPLASH_ROTATION_DEGREES, 1.0f, 0.1f, 0.1f);
    glTranslated(-SPLASH_CENTER_X, -SPLASH_CENTER_Y, -SPLASH_CENTER_Z);

    DrawSplash();
    glPopMatrix();

    glColor3ub(220, 220, 220);
    glTranslated(0.0, 0.0, -0.1);
    glPrintCentered(1.2f, "working ");

    if (!g_app.window.commandLine.empty()) {
        const std::string commandLine = W2U(g_app.window.commandLine);
        glPrintCentered(1.0f, commandLine.c_str());
    }
    if (!g_app.scanStatus.empty()) {
        const std::string scanStatus = W2U(g_app.scanStatus);
        glPrintCentered(0.8f, scanStatus.c_str());
    }
    const std::wstring watchStatus = WatcherStatusText();
    if (!watchStatus.empty()) {
        const std::string watchStatusUtf8 = W2U(watchStatus);
        glPrintCentered(0.6f, watchStatusUtf8.c_str());
    }
    glPopMatrix();
    glFlush();

    SWAPBUFFERS;

    if (!IsScanning()) {
        StartFullScan();
    }
}
/* main window procedure */
LRESULT CALLBACK MainWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lRet = 1;
    PAINTSTRUCT ps;

    switch (uMsg) {

    case WM_CREATE:
        manage_WM_CREATE(hWnd);
        break;

    case WM_RBUTTONDOWN:
        if (!IsScanning()) {
            manage_WM_LBUTTONDOWN(hWnd, wParam, lParam);
        }

        if (!IsScanning()) {
            if (g_app.foundDirectory) {
                const std::wstring directory = g_app.foundDirectory->FullPath();
                ShellExecuteW(hWnd, L"explore", directory.c_str(), NULL, NULL, SW_SHOWNORMAL);
            }
        }
        break;

    case WM_PAINT:
        BeginPaint(hWnd, &ps);
        if (!g_app.created) {
            startup();
        } else {
            drawScene();
        }
        EndPaint(hWnd, &ps);
        break;
    case WM_COMPLETE:
        manage_WM_COMPLETE(hWnd, wParam, lParam);
        break;
    case WM_WATCHER_BATCH:
        manage_WM_WATCHER_BATCH(hWnd, wParam, lParam);
        break;
    case WM_TIMER:
        if (wParam == TIMER_REFRESH_SCHEDULER) {
            HandleRefreshSchedulerTimer();
            break;
        }
        lRet = DefWindowProc(hWnd, uMsg, wParam, lParam);
        break;

    case WM_SIZE:
        if (IsScanning() && !g_app.created) {
            RECT rect;
            GetClientRect(hWnd, &rect);
            resize(0, 0, rect.right, rect.bottom);
            startup();
        } else {
            manage_WM_SIZE(hWnd, wParam, lParam);
        }
        break;

    case WM_CLOSE:
        StopActiveWatcher();
        SupersedeActiveScan();
        if (g_app.window.hRC) {
            wglDeleteContext(g_app.window.hRC);
        }
        if (g_app.window.hDC) {
            ReleaseDC(hWnd, g_app.window.hDC);
        }
        g_app.window.hRC = 0;
        g_app.window.hDC = 0;

        DestroyWindow(hWnd);
        break;

    case WM_DESTROY:
        StopActiveWatcher();
        SupersedeActiveScan();
        KillFont();
        if (g_app.window.hRC) {
            wglDeleteContext(g_app.window.hRC);
        }
        if (g_app.window.hDC) {
            ReleaseDC(hWnd, g_app.window.hDC);
        }

        PostQuitMessage(0);
        break;

        /*case WM_LBUTTONDOWN:
        manage_WM_LBUTTONDOWN(hWnd,wParam, lParam);

        break;*/

    case WM_LBUTTONDBLCLK:
        if (!IsScanning()) {
            manage_WM_LBUTTONDOWN(hWnd, wParam, lParam);

            if (g_app.foundDirectory && g_app.foundDirectory->Step() != 1) {
                g_app.currentDirectory = g_app.foundDirectory;
            } else if (g_app.foundDirectory && g_app.foundDirectory->Step() == 1) {
                g_app.currentDirectory = RootDirectory();
            }

            g_app.foundDirectory = NULL;

            drawScene();
        }

        break;

    case WM_MOUSEMOVE:
        if (!IsScanning()) {
            manage_WM_LBUTTONDOWN(hWnd, wParam, lParam);
        }
        break;
    case WM_KEYDOWN:
        switch (wParam) {
        case VK_F5:

            // Process the F5 key.
            startup();

            break;

#ifdef _DEBUG
        case 'R':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_app.foundDirectory ? g_app.foundDirectory : g_app.currentDirectory;
                if (targetDirectory) {
                    StartSubtreeScanFromPath(targetDirectory->FullPath());
                }
                break;
            }
            break;

        case 'D':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_app.foundDirectory ? g_app.foundDirectory : g_app.currentDirectory;
                if (targetDirectory) {
                    if (!MarkNearestDirectoryDirtyFromPath(targetDirectory->FullPath())) {
                        MarkDirectoryDirectDirty(targetDirectory);
                    }
                    g_app.scanStatus = L"Marked cached directory stale.";
                    drawScene();
                }
                break;
            }
            break;

        case 'C':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_app.foundDirectory ? g_app.foundDirectory : g_app.currentDirectory;
                if (targetDirectory) {
                    ClearDirtySubtree(targetDirectory);
                    g_app.scanStatus = L"Cleared cached stale state.";
                    drawScene();
                }
                break;
            }
            break;

        case VK_DELETE:
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_app.foundDirectory ? g_app.foundDirectory : g_app.currentDirectory;
                if (targetDirectory) {
                    ApplyKnownDirectoryDeleteFromPath(targetDirectory->FullPath());
                }
                break;
            }
            break;
#endif

        default:
            if (!IsScanning()) {
                switch (wParam) {
            case VK_LEFT:

                // Process the LEFT ARROW key.

                break;

            case VK_RIGHT:

                // Process the RIGHT ARROW key.

                break;

            case VK_UP:

                // Process the UP ARROW key.

                break;

            case VK_DOWN:

                // Process the DOWN ARROW key.

                break;

                // Process other non-character keystrokes.

            default:
                break;
                }
            }
        }

    default:
        lRet = DefWindowProc(hWnd, uMsg, wParam, lParam);
        break;
    }

    return lRet;
}

BOOL bSetupPixelFormat(HDC hdc)
{
    PIXELFORMATDESCRIPTOR pfd, *ppfd;
    int pixelformat;

    ppfd = &pfd;

    ppfd->nSize = sizeof(PIXELFORMATDESCRIPTOR);
    ppfd->nVersion = 1;
    ppfd->dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    // PFD_DOUBLEBUFFER; PFD_SUPPORT_GDI
    ppfd->dwLayerMask = PFD_MAIN_PLANE;
    ppfd->iPixelType = PFD_TYPE_RGBA; // PFD_TYPE_COLORINDEX;
    ppfd->cColorBits = 8;
    ppfd->cDepthBits = 16;
    ppfd->cAccumBits = 0;
    ppfd->cStencilBits = 0;

    pixelformat = ChoosePixelFormat(hdc, ppfd);

    if ((pixelformat = ChoosePixelFormat(hdc, ppfd)) == 0) {
        MessageBoxW(NULL, L"ChoosePixelFormat failed", L"Error", MB_OK);
        return FALSE;
    }

    if (SetPixelFormat(hdc, pixelformat, ppfd) == FALSE) {
        MessageBoxW(NULL, L"SetPixelFormat failed", L"Error", MB_OK);
        return FALSE;
    }

    return TRUE;
}

/* OpenGL code */

GLvoid resize(GLsizei x, GLsizei y, GLsizei width, GLsizei height)
{
    GLfloat aspect;

    /*	char s[1024];
    mb_log("resize: \n");
    mb_log("\tglViewport( x, y, width, height ): \n");

    sprintf(s,"\tx: %d y: %d w: %d h: %d\n",x,y,width,height);
    mb_log(s);
    */
    glViewport(x, y, width, height);
    if (width > height) {
        aspect = (GLfloat)width / height;
        g_app.projectionWidth = 6.0 * aspect;
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluOrtho2D(-3.0 * aspect, 3.0 * aspect, -3.0, 3.0);
    } else {
        aspect = (GLfloat)height / width;
        g_app.projectionWidth = 6.0;
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluOrtho2D(-3.0, 3.0, -3.0 * aspect, 3.0 * aspect);
    }
    glMatrixMode(GL_MODELVIEW);
}

DWORD WINAPI createObjects(LPVOID lpParam)
{
    std::unique_ptr<ScanRequest> request(reinterpret_cast<ScanRequest*>(lpParam));
    if (!request) {
        return 0;
    }

    std::unique_ptr<ScanResult> result(new ScanResult());
    result->kind = request->kind;
    result->generation = request->generation;
    result->rootPath = request->rootPath;
    result->targetPath = request->targetPath;
    result->targetParentPath = request->targetParentPath;
    result->oldTargetSize = request->oldTargetSize;
    result->targetMissing = false;
    result->canceled = false;
    result->root.reset(new DirectoryNode());

    if (request->cancelFlag && request->cancelFlag->load()) {
        result->canceled = true;
        result->root.reset();
    } else if (request->kind == ScanRequestKind::Subtree && !IsExistingDirectory(request->targetPath)) {
        result->targetMissing = true;
        result->root.reset();
    } else {
        const std::wstring scanRoot =
            request->kind == ScanRequestKind::Subtree ? request->targetPath : request->rootPath;
        const std::wstring displayName =
            request->kind == ScanRequestKind::Subtree ? request->displayName : request->rootPath;
        std::wstring scanPath = ScannerPathFromRoot(scanRoot);
        g_app.directoryScanner.Scan(*result->root, scanPath, displayName, request->cancelFlag.get());
        if (request->cancelFlag && request->cancelFlag->load()) {
            result->canceled = true;
            result->root.reset();
        }
    }

    ScanResult* postedResult = result.release();
    if (!PostMessage(g_app.window.hWnd, WM_COMPLETE, 0, reinterpret_cast<LPARAM>(postedResult))) {
        delete postedResult;
    }

    return 0;
}

DWORD WINAPI deleteObjects()
{
    if (g_app.currentDirectory) {
        g_app.currentDirectory->ClearChildren();
    }
    return 0;
}

GLvoid initializeGL()
{
    glClearColor(.9f, .9f, .9f, 1.f);
    glClearDepth(1.0);
    glEnable(GL_DEPTH_TEST);
    BuildFont();
}

GLvoid drawScene(GLvoid)
{
    DirectoryNode* rootDirectory = RootDirectory();
    if (!g_app.currentDirectory) {
        g_app.currentDirectory = rootDirectory;
    }
    if (!g_app.currentDirectory) {
        return;
    }

    glClearColor(1, 1, 1, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glPushMatrix();
    //
    glTranslated(0.0, 0.0, -0.9);

    RadialLayout::Paint(*g_app.currentDirectory, g_app.radialRenderer, 360.0f, 0, 1, 0, false);
    // todo fix this double call and use vertex buffer

    glPopMatrix();

    if (g_app.foundDirectory) {

        g_app.radialRenderer.Repaint(*g_app.foundDirectory, true);

        const std::string status = W2U(CurrentStatusText());

        if (g_app.currentDirectory != rootDirectory) {
            g_app.radialRenderer.StatusMessage(*g_app.foundDirectory, status.c_str(), "UP");
        } else {
            g_app.radialRenderer.StatusMessage(*g_app.foundDirectory, status.c_str(), " ");
        }
    } else {

        const std::string status = W2U(CurrentStatusText());

        g_app.radialRenderer.StatusMessage(*g_app.currentDirectory, status.c_str(), " ");
    }

    SWAPBUFFERS;
}

GLvoid glPrint(const char* fmt, ...) // Custom GL "Print" Routine
{
    char text[256]; // Holds Our String
    va_list ap;     // Pointer To List Of Arguments

    if (fmt == NULL) { // If There's No Text
        return;        // Do Nothing
    }

    va_start(ap, fmt);                      // Parses The String For Variables
    vsnprintf(text, sizeof(text), fmt, ap); // And Converts Symbols To Actual Numbers
    va_end(ap);                             // Results Are Stored In Text

    glPushAttrib(GL_LIST_BIT);                                               // Pushes The Display List Bits
    glListBase(base - 32);                                                   // Sets The Base Character to 32
    glCallLists(static_cast<GLsizei>(strlen(text)), GL_UNSIGNED_BYTE, text); // Draws The Display List Text
    glPopAttrib();                                                           // Pops The Display List Bits
}

// DEBUG FUNCTIONS
// ---------------

void mb_log(const char* sL)
{
    /*
    FILE *f;
    f=fopen("c:\\easylog.txt","a+");
    fprintf(f,sL);
    fclose(f);*/
}

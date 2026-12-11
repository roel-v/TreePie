#include "ScanSession.h"
#include "TreePieApp.h"
#include "ScanWorker.h"
#include "PathUtils.h"
#include <filesystem>
#include <ctime>

static std::wstring FormatCapture(INT64 capture)
{
    time_t time = static_cast<time_t>(capture);
    tm local{};
    wchar_t text[64]{};
    if (localtime_s(&local, &time) || !wcsftime(text, 64, L"%Y-%m-%d %H:%M:%S", &local)) return L"Cached chart";
    return std::wstring(L"Cached ") + text;
}

bool ScanSession::IsWatchEnabled() const
{
    return watchCoordinator.IsEnabled();
}

std::wstring ScanSession::WatcherStatusText() const
{
    return watchCoordinator.StatusText();
}

static void AppendStatusPart(std::wstring& status, const std::wstring& part)
{
    if (part.empty()) {
        return;
    }

    status += L" - ";
    status += part;
}

bool ScanSession::AccountWatcherBatchForScheduler(const WatcherEventBatch& batch)
{
    const bool mapSpecificEvents =
        refreshScheduler.AccountWatcherBatch(batch, app.window.hWnd);
    if (refreshScheduler.State() == RefreshSchedulerState::Cooldown) {
        watchCoordinator.SetStatus(WatcherStatus::Cooldown);
    } else if (mapSpecificEvents) {
        watchCoordinator.SetStatus(WatcherStatus::Dirty);
    }
    return mapSpecificEvents;
}

void ScanSession::HandleRefreshSchedulerTimer()
{
    if (!IsWatchEnabled()) return;
    const RefreshSchedulerTimerResult result = refreshScheduler.HandleTimer(
        app.window.hWnd,
        scanCoordinator.IsScanning(),
        app.directoryModel.Root(),
        [this](const std::wstring& path) { return app.directoryModel.FindIndexedDirectory(path); },
        [this](DirectoryNode* directory) { return StartSubtreeScan(directory); },
        this->status);

    if (result == RefreshSchedulerTimerResult::None) {
        return;
    }
    if (result == RefreshSchedulerTimerResult::RedrawDirty) {
        watchCoordinator.SetStatus(WatcherStatus::Dirty);
    }
    InvalidateRect(app.window.hWnd, nullptr, FALSE);
}

bool ScanSession::SchedulerAllowsKnownDeleteRepair()
{
    return refreshScheduler.AllowsKnownDeleteRepair(scanCoordinator.IsScanning());
}

bool ScanSession::QueuePartialRepairCandidateForWatcherEvent(const WatcherEventRecord& event, const std::wstring& eventPath)
{
    return refreshScheduler.QueuePartialRepairCandidateForWatcherEvent(
        event,
        eventPath,
        app.directoryModel.Root(),
        [this](const std::wstring& path) { return app.directoryModel.FindIndexedDirectory(path); },
        [this](const std::wstring& path) { return app.directoryModel.FindNearestIndexedDirectory(path); });
}

void ScanSession::NoteCheapRepairCompleted()
{
    refreshScheduler.NoteCheapRepairCompleted(app.window.hWnd);
}

void ScanSession::StopActiveWatcher()
{
    watchCoordinator.Stop();
    refreshScheduler.Reset(app.window.hWnd);
}

void ScanSession::StartWatcherForRoot(const std::wstring& rootPath)
{
    if (!IsWatchEnabled()) {
        StopActiveWatcher();
        return;
    }

    if (rootPath.empty()) {
        StopActiveWatcher();
        watchCoordinator.SetStatus(WatcherStatus::Unavailable);
        this->status = L"Filesystem watch unavailable.";
        return;
    }

    if (!watchCoordinator.Start(app.window.hWnd, TIMER_WATCHER_BATCH, rootPath)) {
        this->status = L"Filesystem watch unavailable.";
    }
}

static std::wstring WatcherEventAbsolutePath(const WatcherEventBatch& batch, const WatcherEventRecord& event)
{
    std::filesystem::path eventPath(batch.rootPath);
    eventPath /= event.relativePath;
    return NormalizeRootPath(eventPath.wstring());
}

DirectoryNode* ScanSession::ClassifyKnownDirectoryDeleteRepair(const WatcherEventBatch& batch)
{
    if (batch.overflow || batch.malformed || batch.runtimeFailure || batch.events.empty()) {
        return nullptr;
    }

    size_t removedCount = 0;
    std::wstring removedPath;
    for (std::vector<WatcherEventRecord>::const_iterator event = batch.events.begin(); event != batch.events.end();
         ++event) {
        if (event->relativePath.empty()) {
            return nullptr;
        }

        if (event->action != FILE_ACTION_REMOVED) {
            return nullptr;
        }

        ++removedCount;
        if (removedCount > 1) {
            return nullptr;
        }
        removedPath = WatcherEventAbsolutePath(batch, *event);
    }

    DirectoryNode* directory = app.directoryModel.FindIndexedDirectory(removedPath);
    if (!directory || directory == app.directoryModel.Root()) {
        return nullptr;
    }

    return directory;
}

void ScanSession::HandleWatcherBatch(WatcherEventBatch& batch, bool allowCheapDelete)
{
    if (!watchCoordinator.IsCurrentBatch(batch)) {
        return;
    }

    if (batch.runtimeFailure) {
        watchCoordinator.MarkRuntimeFailure();
        app.directoryModel.MarkRootDirectoryDirty();
        refreshScheduler.MarkUncertainDirty();
        refreshScheduler.Reset(app.window.hWnd);
        this->status = L"Filesystem watch stopped; press F5 to rescan.";
        app.radialRenderer.Invalidate();
        InvalidateRect(app.window.hWnd, nullptr, FALSE);
        return;
    }

    bool uncertain = batch.overflow || batch.malformed;
    size_t markedCount = 0;
    const auto previousState = refreshScheduler.State();
    const bool mapSpecificEvents = AccountWatcherBatchForScheduler(batch);
    DirectoryNode* knownDelete =
        allowCheapDelete && SchedulerAllowsKnownDeleteRepair() ? ClassifyKnownDirectoryDeleteRepair(batch) : nullptr;
    if (knownDelete) {
        if (ApplyKnownDirectoryDelete(knownDelete, L"Removed cached deleted directory.", false)) {
            NoteCheapRepairCompleted();
            if (refreshScheduler.State() == RefreshSchedulerState::Cooldown) {
                watchCoordinator.SetStatus(WatcherStatus::Cooldown);
            } else {
                watchCoordinator.SetStatus(app.directoryModel.TreeHasDirtyState() ? WatcherStatus::Dirty : WatcherStatus::WatchingActiveRoot);
            }
            InvalidateRect(app.window.hWnd, nullptr, FALSE);
            return;
        }

        uncertain = true;
    }

    if (!mapSpecificEvents) {
        const bool alreadyDirty = app.directoryModel.Root() && app.directoryModel.Root()->IsDirectDirty();
        app.directoryModel.MarkRootDirectoryDirty();
        refreshScheduler.MarkUncertainDirty();
        if (alreadyDirty && previousState == refreshScheduler.State()) {
            return;
        }
        uncertain = true;
        markedCount = 1;
    } else {
        for (std::vector<WatcherEventRecord>::const_iterator event = batch.events.begin(); event != batch.events.end();
             ++event) {
            if (event->relativePath.empty()) {
                app.directoryModel.MarkRootDirectoryDirty();
                refreshScheduler.MarkUncertainDirty();
                uncertain = true;
                ++markedCount;
                continue;
            }

            const std::wstring eventPath = WatcherEventAbsolutePath(batch, *event);
            if (app.directoryModel.MarkNearestDirectoryDirtyFromPath(eventPath)) {
                ++markedCount;
            } else {
                app.directoryModel.MarkRootDirectoryDirty();
                refreshScheduler.MarkUncertainDirty();
                uncertain = true;
                ++markedCount;
            }

            if (!QueuePartialRepairCandidateForWatcherEvent(*event, eventPath)) {
                uncertain = true;
            }
        }

        if (uncertain) {
            app.directoryModel.MarkRootDirectoryDirty();
            refreshScheduler.MarkUncertainDirty();
        }
    }

    if (markedCount > 0 || uncertain) {
        app.radialRenderer.Invalidate();
        if (refreshScheduler.State() == RefreshSchedulerState::Cooldown) {
            watchCoordinator.SetStatus(WatcherStatus::Cooldown);
            this->status = L"Filesystem churn detected; refresh cooldown active.";
        } else {
            watchCoordinator.SetStatus(WatcherStatus::Dirty);
            this->status =
                uncertain ? L"Filesystem changes require a full refresh." : L"Filesystem changes detected.";
        }
        InvalidateRect(app.window.hWnd, nullptr, FALSE);
    }
}
bool ScanSession::StartScanRequest(std::unique_ptr<ScanRequest> request, const std::wstring& status)
{
    if (rootPath_.empty()) {
        this->status = L"No folder selected.";
        return false;
    }

    this->status = status;

    request->deliveryLock = &resultDelivery;
    request->notifyWindow = app.window.hWnd;
    const bool fullScan = request->kind == ScanRequestKind::FullRoot;
    if (fullScan && IsWatchEnabled()) {
        StartWatcherForRoot(request->rootPath);
        request->watcherReady = WatcherReady();
    }
    const bool showProgress = fullScan && !app.created;
    if (showProgress) {
        request->progress = std::make_shared<ScanProgress>();
    }
    if (!scanCoordinator.Start(std::move(request), RunScanWorker)) {
        this->status = L"Could not start refresh.";
        return false;
    }

    verifyingFullRoot = fullScan;
    if (showProgress) {
        SetTimer(app.window.hWnd, TIMER_STARTUP_PROGRESS, 500, nullptr);
    }
    if (IsWatchEnabled()) {
        refreshScheduler.NoteScanStarted(fullScan, app.window.hWnd);
    }
    return true;
}

bool ScanSession::StartFullScan(bool trySnapshot)
{
    std::unique_ptr<ScanRequest> request(new ScanRequest());
    request->kind = ScanRequestKind::FullRoot;
    request->trySnapshot = trySnapshot;
    request->rootPath = rootPath_;
    request->targetPath = request->rootPath;
    request->targetParentPath.clear();
    request->displayName = request->rootPath;

    return StartScanRequest(std::move(request), L"Scanning...");
}

void ScanSession::ToggleWatchMode()
{
    watchCoordinator.SetEnabled(!IsWatchEnabled());
    if (IsWatchEnabled()) {
        StartFullScan(); // Subscribe before scanning to catch changes made while paused.
    } else {
        StopActiveWatcher();
    }
    InvalidateRect(app.window.hWnd, nullptr, FALSE);
}

bool ScanSession::StartSubtreeScan(DirectoryNode* targetDirectory)
{
    if (!targetDirectory) {
        return false;
    }

    if (targetDirectory == app.directoryModel.Root()) {
        return StartFullScan();
    }

    DirectoryNode* parent = targetDirectory->Parent();
    if (!parent) {
        return StartFullScan();
    }

    std::unique_ptr<ScanRequest> request(new ScanRequest());
    request->kind = ScanRequestKind::Subtree;
    request->rootPath = rootPath_;
    request->targetPath = NormalizeRootPath(targetDirectory->FullPath());
    request->targetParentPath = NormalizeRootPath(parent->FullPath());
    request->displayName = targetDirectory->Name();

    return StartScanRequest(std::move(request), L"Refreshing subtree...");
}

bool ScanSession::StartSubtreeScanFromPath(const std::wstring& path)
{
    DirectoryNode* targetDirectory = app.directoryModel.FindNearestIndexedDirectory(path);
    if (!targetDirectory) {
        return StartFullScan();
    }

    return StartSubtreeScan(targetDirectory);
}

bool ScanSession::ApplyKnownDirectoryDelete(DirectoryNode* targetDirectory,
                               const std::wstring& status,
                               bool redraw)
{
    if (!targetDirectory) {
        return false;
    }

    scanCoordinator.Supersede();

    DirectoryNode* root = app.directoryModel.Root();
    if (targetDirectory == root) {
        return StartFullScan();
    }

    DirectoryNode* parent = targetDirectory->Parent();
    if (!parent) {
        return StartFullScan();
    }

    const auto path = app.ViewedPath();
    if (!app.directoryModel.RemoveSubtree(*targetDirectory)) {
        return StartFullScan();
    }
    app.RestorePublishedView(path);
    this->status = status;
    if (redraw) {
        InvalidateRect(app.window.hWnd, nullptr, FALSE);
    }
    return true;
}

bool ScanSession::ApplyKnownDirectoryDeleteFromPath(const std::wstring& path)
{
    DirectoryNode* targetDirectory = app.directoryModel.FindIndexedDirectory(path);
    if (!targetDirectory) {
        return StartFullScan();
    }

    return ApplyKnownDirectoryDelete(targetDirectory);
}

bool ScanSession::PublishScanResult(ScanResult& result)
{
    if (result.kind == ScanRequestKind::Subtree) {
        if (result.targetMissing || !result.root) {
            DirectoryNode* target = app.directoryModel.FindIndexedDirectory(result.targetPath);
            if (target && target != app.directoryModel.Root()) {
                return ApplyKnownDirectoryDelete(target, L"Removed missing refreshed directory.");
            } else {
                if (!app.directoryModel.MarkNearestDirectoryDirtyFromPath(result.targetPath)) {
                    app.directoryModel.MarkRootDirectoryDirty();
                }
                refreshScheduler.MarkUncertainDirty();
                if (IsWatchEnabled()) {
                    refreshScheduler.NotePartialRefreshFailed(app.window.hWnd);
                    this->status = L"Partial refresh failed; retrying after cooldown.";
                } else {
                    this->status = L"Partial refresh failed; press F5 to rescan.";
                }
            }
            return false;
        }

        DirectoryNode* target = app.directoryModel.FindIndexedDirectory(result.targetPath);
        DirectoryNode* parent = app.directoryModel.FindIndexedDirectory(result.targetParentPath);
        if (!target || !parent || target->Parent() != parent) {
            StartFullScan();
            return false;
        }

        const auto path = app.ViewedPath();
        DirectoryNode* replacement = app.directoryModel.ReplaceSubtree(*target, std::move(result.root));
        if (!replacement) {
            StartFullScan();
            return false;
        }

        app.RestorePublishedView(path);
        this->status = L"Subtree refreshed.";
        return true;
    }

    const auto previousPath = app.ViewedPath();
    app.directoryModel.SwapRoot(result.root, result.pathIndex);
    app.RestorePublishedView(previousPath);
    app.created = true;

    if (!result.status.empty()) {
        this->status = result.status;
    } else if (this->status == L"Scanning...") {
        this->status.clear();
    }
    return true;
}

std::wstring ScanSession::CurrentStatusText()
{
    std::wstring status;
    AppendStatusPart(status, cachedCapture);
    AppendStatusPart(status, this->status);
    AppendStatusPart(status, WatcherStatusText());
    AppendStatusPart(status, refreshScheduler.StatusText());

    return status;
}

void ScanSession::Discard(ScanResult& result)
{
    std::vector<SnapshotRow> rows;
    if (result.capture) rows = std::move(result.capture->rows);
    snapshotWriter.Retire({std::move(result.root), std::move(result.pathIndex), std::move(rows)});
}

void ScanSession::Accept(std::unique_ptr<ScanResult> result)
{
    const HWND hWnd = app.window.hWnd;
    if (!result) {
        return;
    }

    if (!scanCoordinator.IsCurrentResult(*result)) {
        Discard(*result);
        return;
    }

    KillTimer(hWnd, TIMER_STARTUP_PROGRESS);
    app.volumeSpace = result->volumeSpace;
    if (result->cached) {
        PublishScanResult(*result);
#ifdef TREEPIE_CACHE_TEST
        SetPropW(hWnd, L"TreePie.Cached", reinterpret_cast<HANDLE>(GetTickCount64()));
#endif
        cachedCapture = FormatCapture(result->cached->captureTime);
        this->status = L"Verifying...";
        snapshotWriter.Touch(std::move(*result->cached), {std::move(result->root), std::move(result->pathIndex)});
        InvalidateRect(hWnd, nullptr, FALSE);
        return;
    }
    scanCoordinator.CompleteCurrent();
    verifyingFullRoot = false;
    const bool publishedFullRoot = result->kind == ScanRequestKind::FullRoot;
    if (result->outcome == ScanOutcome::Failed || (publishedFullRoot && result->targetMissing)) {
#ifdef TREEPIE_CACHE_TEST
        SetPropW(hWnd, L"TreePie.Failed", reinterpret_cast<HANDLE>(GetTickCount64()));
#endif
        this->status = L"Could not verify this directory. Press F5 to retry.";
        if (!publishedFullRoot && IsWatchEnabled()) refreshScheduler.NotePartialRefreshFailed(hWnd);
        Discard(*result);
        InvalidateRect(hWnd, nullptr, FALSE);
        return;
    }
    if (!PublishScanResult(*result)) {
        Discard(*result);
        InvalidateRect(hWnd, nullptr, FALSE);
        return;
    }
#ifdef TREEPIE_CACHE_TEST
    SetPropW(hWnd, L"TreePie.LastLive", reinterpret_cast<HANDLE>(GetTickCount64()));
#endif
    if (publishedFullRoot) {
#ifdef TREEPIE_CACHE_TEST
        SetPropW(hWnd, L"TreePie.Verified", reinterpret_cast<HANDLE>(GetTickCount64()));
#endif
        cachedCapture.clear();
        if (this->status == L"Verifying...") this->status.clear();
    }
    RetiredTree retired{std::move(result->root), std::move(result->pathIndex)};
    if (result->capture) snapshotWriter.Save(std::move(*result->capture), std::move(retired));
    else snapshotWriter.Retire(std::move(retired));

    if (publishedFullRoot && IsWatchEnabled()) {
        if (auto batch = TakeWatcherBatch()) HandleWatcherBatch(*batch, false);
    }
    if (IsWatchEnabled() && !scanCoordinator.IsScanning() && watchCoordinator.Status() != WatcherStatus::Unavailable) {
        refreshScheduler.NoteScanPublished(app.directoryModel);
        if (refreshScheduler.State() == RefreshSchedulerState::Cooldown) {
            watchCoordinator.SetStatus(WatcherStatus::Cooldown);
        } else {
            watchCoordinator.SetStatus(app.directoryModel.TreeHasDirtyState() ? WatcherStatus::Dirty : WatcherStatus::WatchingActiveRoot);
        }
    }
    InvalidateRect(hWnd, nullptr, FALSE);
}

void ScanSession::Open(const std::wstring& path, bool watch)
{
    rootPath_ = NormalizeRootPath(path);
    watchCoordinator.SetEnabled(watch);
    StartFullScan(true);
}

void ScanSession::TakeWatcherEvents()
{
    if (!IsWatchEnabled() || verifyingFullRoot) return;
    if (auto batch = TakeWatcherBatch()) HandleWatcherBatch(*batch);
}

void ScanSession::Close()
{
    StopActiveWatcher();
    {
        std::lock_guard<std::mutex> guard(resultDelivery);
        scanCoordinator.Supersede();
        MSG pending{};
        while (PeekMessage(&pending, app.window.hWnd, WM_COMPLETE, WM_COMPLETE, PM_REMOVE)) {
            std::unique_ptr<ScanResult> result(reinterpret_cast<ScanResult*>(pending.lParam));
            if (result) Discard(*result);
        }
    }
    scanCoordinator.Shutdown();
    std::unique_ptr<DirectoryNode> retired;
    DirectoryModel::PathIndex index;
    app.directoryModel.SwapRoot(retired, index);
    app.currentDirectory = app.foundDirectory = nullptr;
    app.radialRenderer.Invalidate();
    snapshotWriter.Retire({std::move(retired), std::move(index)});
}

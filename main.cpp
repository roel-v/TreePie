/**********************************************************
FILE:	main.cpp
AUTHOR:	Marco Borgna borgna.marco@gmail.com
DATE:	August 2001

note:

Windows message loop and obj creation

***********************************************************
Copyright (c) 2001/2009, Marco Borgna (mailto:borgna.marco@gmail.com)
*/

#include "ChartMetrics.h"
#include "WindowPlacement.h"
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <GL/gl.h>

#include <commctrl.h>
#include <stdio.h>
#include <math.h>
#include "CommandLineOptions.h"
#include "DirectoryModel.h"
#include "DirectoryNode.h"
#include "DirectoryScanner.h"
#include "OpenGLRadialRenderer.h"
#include "OpenGLScene.h"
#include "OpenGLView.h"
#include "PathUtils.h"
#include "ScanCoordinator.h"
#include "TreePieApp.h"
#include "Utf8.h"
#include "resource.h"
#include "OpenfileBox.h" // Classi di winmain
#include "WatchCoordinator.h"
#include "Watcher.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <memory>
#include <vector>

/* Windows globals, defines, and prototypes */
WCHAR szAppName[] = L"TreePie";

#define BLACK_INDEX 0
#define WHITE_INDEX 1

#define RED_INDEX 13
#define GREEN_INDEX 14
#define BLUE_INDEX 16
#define WIDTH 800
#define HEIGHT 700
#define WM_COMPLETE (WM_USER + 0)
#define TIMER_WATCHER_BATCH 2
#define TIMER_STARTUP_PROGRESS 3
#define TIMER_REFRESH_SCHEDULER 1
#define TIMER_REVIEW_CLICK 4

LRESULT CALLBACK MainWndProc(HWND, UINT, WPARAM, LPARAM);

#define GLOBE 1
#define FIND 2
#define WM_SHELLNOTIFY WM_USER + 2

GLvoid drawScene(GLvoid);
DWORD WINAPI createObjects(LPVOID);

namespace {
DirectoryNode* RootDirectory();
bool StartSubtreeScan(DirectoryNode* targetDirectory);
bool ApplyKnownDirectoryDelete(DirectoryNode* targetDirectory, const std::wstring& status, bool redraw);
} // namespace

TreePieApp g_app;

namespace {
SnapshotWriter snapshotWriter;
std::mutex resultDelivery;

void PostScanResult(const ScanRequest& request, std::unique_ptr<ScanResult> result)
{
    std::lock_guard<std::mutex> lock(resultDelivery);
    if (!request.cancelFlag->load() &&
        PostMessage(request.notifyWindow, WM_COMPLETE, 0, reinterpret_cast<LPARAM>(result.get()))) result.release();
}
std::wstring cachedCapture;
bool verifyingFullRoot = false;
bool startupRequested = false;
std::wstring pressedPath;
bool pressedWatch = false;

bool OverWatchControl(HWND window, LPARAM position)
{
    RECT rect;
    GetClientRect(window, &rect);
    const int x = GET_X_LPARAM(position), y = GET_Y_LPARAM(position);
    return x >= rect.right - ChartMetrics::watchWidth && x < rect.right &&
           y >= rect.bottom - ChartMetrics::watchHeight && y < rect.bottom;
}

std::wstring FormatCapture(INT64 capture)
{
    time_t time = static_cast<time_t>(capture);
    tm local{};
    wchar_t text[64]{};
    if (localtime_s(&local, &time) || !wcsftime(text, 64, L"%Y-%m-%d %H:%M:%S", &local)) return L"Cached chart";
    return std::wstring(L"Cached ") + text;
}
std::wstring pendingReviewPath;

void ApplyPendingReviewClick(HWND window)
{
    KillTimer(window, TIMER_REVIEW_CLICK);
    if (pendingReviewPath.empty()) return;
    g_app.review.TogglePath(pendingReviewPath);
    pendingReviewPath.clear();
    InvalidateRect(window, nullptr, FALSE);
}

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

std::wstring SchedulerStatusText()
{
    return g_app.refreshScheduler.StatusText();
}

bool IsScanning()
{
    return g_app.scanCoordinator.IsScanning();
}

DirectoryNode* RootDirectory()
{
    return g_app.directoryModel.Root();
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

void MarkRootDirectoryDirty()
{
    g_app.directoryModel.MarkRootDirectoryDirty();
}

void MarkSchedulerUncertainDirty()
{
    g_app.refreshScheduler.MarkUncertainDirty();
}

bool TreeHasDirtyState()
{
    return g_app.directoryModel.TreeHasDirtyState();
}

bool AccountWatcherBatchForScheduler(const WatcherEventBatch& batch)
{
    const bool mapSpecificEvents =
        g_app.refreshScheduler.AccountWatcherBatch(batch, g_app.window.hWnd);
    if (g_app.refreshScheduler.State() == RefreshSchedulerState::Cooldown) {
        SetWatcherStatus(WatcherStatus::Cooldown);
    } else if (mapSpecificEvents) {
        SetWatcherStatus(WatcherStatus::Dirty);
    }
    return mapSpecificEvents;
}

void HandleRefreshSchedulerTimer()
{
    const RefreshSchedulerTimerResult result = g_app.refreshScheduler.HandleTimer(
        g_app.window.hWnd,
        IsScanning(),
        RootDirectory(),
        [](const std::wstring& path) { return FindIndexedDirectory(path); },
        [](DirectoryNode* directory) { return StartSubtreeScan(directory); },
        g_app.scanStatus);

    if (result == RefreshSchedulerTimerResult::None) {
        return;
    }
    if (result == RefreshSchedulerTimerResult::RedrawDirty) {
        SetWatcherStatus(WatcherStatus::Dirty);
    }
    drawScene();
}

bool SchedulerAllowsKnownDeleteRepair()
{
    return g_app.refreshScheduler.AllowsKnownDeleteRepair(IsScanning());
}

bool QueuePartialRepairCandidateForWatcherEvent(const WatcherEventRecord& event, const std::wstring& eventPath)
{
    return g_app.refreshScheduler.QueuePartialRepairCandidateForWatcherEvent(
        event,
        eventPath,
        RootDirectory(),
        [](const std::wstring& path) { return FindIndexedDirectory(path); },
        [](const std::wstring& path) { return FindNearestIndexedDirectory(path); });
}

void NoteCheapRepairCompleted()
{
    g_app.refreshScheduler.NoteCheapRepairCompleted(g_app.window.hWnd);
}

void StopActiveWatcher()
{
    g_app.watchCoordinator.Stop();
    g_app.refreshScheduler.Reset(g_app.window.hWnd);
}

void StartWatcherForRoot(const std::wstring& rootPath)
{
    if (!IsWatchEnabled()) {
        StopActiveWatcher();
        return;
    }

    if (rootPath.empty()) {
        StopActiveWatcher();
        SetWatcherStatus(WatcherStatus::Unavailable);
        g_app.scanStatus = L"Filesystem watch unavailable.";
        return;
    }

    if (!g_app.watchCoordinator.Start(g_app.window.hWnd, TIMER_WATCHER_BATCH, rootPath)) {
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

void HandleWatcherBatch(WatcherEventBatch& batch, bool allowCheapDelete = true)
{
    if (!g_app.watchCoordinator.IsCurrentBatch(batch)) {
        return;
    }

    if (batch.runtimeFailure) {
        g_app.watchCoordinator.MarkRuntimeFailure();
        MarkRootDirectoryDirty();
        MarkSchedulerUncertainDirty();
        g_app.refreshScheduler.Reset(g_app.window.hWnd);
        g_app.scanStatus = L"Filesystem watch stopped; press F5 to rescan.";
        g_app.radialRenderer.Invalidate();
        InvalidateRect(g_app.window.hWnd, nullptr, FALSE);
        return;
    }

    bool uncertain = batch.overflow || batch.malformed;
    size_t markedCount = 0;
    const auto previousState = g_app.refreshScheduler.State();
    const bool mapSpecificEvents = AccountWatcherBatchForScheduler(batch);
    const KnownDirectoryDeleteRepair knownDelete =
        allowCheapDelete && SchedulerAllowsKnownDeleteRepair() ? ClassifyKnownDirectoryDeleteRepair(batch) : KnownDirectoryDeleteRepair{};
    if (knownDelete.directory) {
        if (ApplyKnownDirectoryDelete(knownDelete.directory, L"Removed cached deleted directory.", false)) {
            NoteCheapRepairCompleted();
            if (g_app.refreshScheduler.State() == RefreshSchedulerState::Cooldown) {
                SetWatcherStatus(WatcherStatus::Cooldown);
            } else {
                SetWatcherStatus(TreeHasDirtyState() ? WatcherStatus::Dirty : WatcherStatus::WatchingActiveRoot);
            }
            InvalidateRect(g_app.window.hWnd, nullptr, FALSE);
            return;
        }

        uncertain = true;
    }

    if (!mapSpecificEvents) {
        const bool alreadyDirty = RootDirectory() && RootDirectory()->IsDirectDirty();
        MarkRootDirectoryDirty();
        MarkSchedulerUncertainDirty();
        if (alreadyDirty && previousState == g_app.refreshScheduler.State()) {
            return;
        }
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
            MarkSchedulerUncertainDirty();
        }
    }

    if (markedCount > 0 || uncertain) {
        g_app.radialRenderer.Invalidate();
        if (g_app.refreshScheduler.State() == RefreshSchedulerState::Cooldown) {
            SetWatcherStatus(WatcherStatus::Cooldown);
            g_app.scanStatus = L"Filesystem churn detected; refresh cooldown active.";
        } else {
            SetWatcherStatus(WatcherStatus::Dirty);
            g_app.scanStatus =
                uncertain ? L"Filesystem changes require a full refresh." : L"Filesystem changes detected.";
        }
        InvalidateRect(g_app.window.hWnd, nullptr, FALSE);
    }
}
} // namespace

// double gnStartAngle=0.;
double pi = 3.141592654;

namespace {
bool StartFullScan(bool trySnapshot = false);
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

    request->notifyWindow = g_app.window.hWnd;
    const bool fullScan = request->kind == ScanRequestKind::FullRoot;
    if (fullScan && IsWatchEnabled()) {
        StartWatcherForRoot(request->rootPath);
        request->watcherReady = WatcherReady();
    }
    const bool showProgress = fullScan && !g_app.created;
    if (showProgress) {
        request->progress = std::make_shared<ScanProgress>();
    }
    if (!g_app.scanCoordinator.Start(std::move(request), createObjects)) {
        g_app.scanStatus = L"Could not start refresh.";
        return false;
    }

    verifyingFullRoot = fullScan;
    if (showProgress) {
        SetTimer(g_app.window.hWnd, TIMER_STARTUP_PROGRESS, 500, nullptr);
    }
    if (IsWatchEnabled()) {
        g_app.refreshScheduler.NoteScanStarted(fullScan, g_app.window.hWnd);
    }
    return true;
}

bool StartFullScan(bool trySnapshot)
{
    std::unique_ptr<ScanRequest> request(new ScanRequest());
    request->kind = ScanRequestKind::FullRoot;
    request->trySnapshot = trySnapshot;
    request->rootPath = NormalizeRootPath(g_app.window.commandLine);
    request->targetPath = request->rootPath;
    request->targetParentPath.clear();
    request->displayName = request->rootPath;
    request->oldTargetSize = RootDirectory() ? RootDirectory()->Size() : 0;
    g_app.window.commandLine = request->rootPath;

    return StartScanRequest(std::move(request), L"Scanning...");
}

void ToggleWatchMode()
{
    SetWatchMode(!IsWatchEnabled());
    if (IsWatchEnabled()) {
        StartFullScan(); // Subscribe before scanning to catch changes made while paused.
    } else {
        StopActiveWatcher();
    }
    InvalidateRect(g_app.window.hWnd, nullptr, FALSE);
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
    g_app.radialRenderer.Invalidate();
    if (!g_app.directoryModel.RemoveSubtree(*targetDirectory)) {
        return StartFullScan();
    }
    parent->PropagateSizeDelta(-removedSize);
    parent->SortChildrenBySize();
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
    g_app.radialRenderer.Invalidate();
    if (result.kind == ScanRequestKind::Subtree) {
        if (result.targetMissing || !result.root) {
            DirectoryNode* target = FindIndexedDirectory(result.targetPath);
            if (target && target != RootDirectory()) {
                ApplyKnownDirectoryDelete(target, L"Removed missing refreshed directory.", false);
                drawScene();
            } else {
                if (!MarkNearestDirectoryDirtyFromPath(result.targetPath)) {
                    MarkRootDirectoryDirty();
                }
                MarkSchedulerUncertainDirty();
                if (IsWatchEnabled()) {
                    g_app.refreshScheduler.NotePartialRefreshFailed(g_app.window.hWnd);
                    g_app.scanStatus = L"Partial refresh failed; retrying after cooldown.";
                } else {
                    g_app.scanStatus = L"Partial refresh failed; press F5 to rescan.";
                }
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
        DirectoryNode* replacement = g_app.directoryModel.ReplaceSubtree(*target, std::move(result.root));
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

        g_app.scanStatus = L"Subtree refreshed.";
        return;
    }

    const std::wstring previousPath = g_app.created && g_app.currentDirectory ? g_app.currentDirectory->FullPath() : L"";
    const std::wstring hoverPath = g_app.foundDirectory ? g_app.foundDirectory->FullPath() : L"";
    g_app.directoryModel.SwapRoot(result.root, result.pathIndex);
    result.snapshot.retiredRoot = std::move(result.root);
    result.snapshot.retiredIndex = std::move(result.pathIndex);
    g_app.currentDirectory = previousPath.empty() ? nullptr : FindNearestIndexedDirectory(previousPath);
    if (!g_app.currentDirectory) {
        g_app.currentDirectory = RootDirectory();
    }
    g_app.foundDirectory = hoverPath.empty() ? nullptr : FindIndexedDirectory(hoverPath);
    g_app.created = true;

    if (!result.status.empty()) {
        g_app.scanStatus = result.status;
    } else if (g_app.scanStatus == L"Scanning...") {
        g_app.scanStatus.clear();
    }

}

std::wstring CurrentStatusText()
{
    std::wstring status;
    AppendStatusPart(status, cachedCapture);
    AppendStatusPart(status, g_app.scanStatus);
    AppendStatusPart(status, WatcherStatusText());
    AppendStatusPart(status, SchedulerStatusText());

    return status;
}

} // namespace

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
    g_app.window.hWnd = CreateWindowW(szAppName, L"TreePie",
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
        CBrowseForFolder sb(g_app.window.hWnd, 0, L"Choose a folder or drive to scan");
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
    ShowTreePieWindow(g_app.window.hWnd, nCmdShow);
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

    if (!SetupOpenGLPixelFormat(g_app.window.hDC)) {
        MessageBoxW(NULL, L"SetupOpenGLPixelFormat failed!", NULL, MB_OK);
    }
    g_app.window.hRC = wglCreateContext(g_app.window.hDC);
    wglMakeCurrent(g_app.window.hDC, g_app.window.hRC);
    GetClientRect(hWnd, &rect);
    ResizeOpenGLViewport(0, 0, rect.right, rect.bottom, g_app.projectionWidth);
    InitializeOpenGLView(g_app.window.hDC);
    g_app.review.Initialize(hWnd);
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

    KillTimer(hWnd, TIMER_STARTUP_PROGRESS);
    g_app.volumeSpace = result->volumeSpace;
    if (result->cached) {
        PublishScanResult(*result);
#ifdef TREEPIE_CACHE_TEST
        SetPropW(hWnd, L"TreePie.Cached", reinterpret_cast<HANDLE>(GetTickCount64()));
#endif
        cachedCapture = FormatCapture(result->snapshot.captureTime);
        g_app.scanStatus = L"Verifying...";
        snapshotWriter.Submit(std::move(result->snapshot));
        InvalidateRect(hWnd, nullptr, FALSE);
        return;
    }
    g_app.scanCoordinator.CompleteCurrent();
    verifyingFullRoot = false;
    const bool publishedFullRoot = result->kind == ScanRequestKind::FullRoot;
    if (result->outcome == ScanOutcome::Failed || (publishedFullRoot && result->targetMissing)) {
#ifdef TREEPIE_CACHE_TEST
        SetPropW(hWnd, L"TreePie.Failed", reinterpret_cast<HANDLE>(GetTickCount64()));
#endif
        g_app.scanStatus = L"Could not verify this directory. Press F5 to retry.";
        if (!publishedFullRoot && IsWatchEnabled()) g_app.refreshScheduler.NotePartialRefreshFailed(hWnd);
        InvalidateRect(hWnd, nullptr, FALSE);
        return;
    }
    PublishScanResult(*result);
#ifdef TREEPIE_CACHE_TEST
    SetPropW(hWnd, L"TreePie.LastLive", reinterpret_cast<HANDLE>(GetTickCount64()));
#endif
    if (publishedFullRoot) {
#ifdef TREEPIE_CACHE_TEST
        SetPropW(hWnd, L"TreePie.Verified", reinterpret_cast<HANDLE>(GetTickCount64()));
#endif
        cachedCapture.clear();
        if (g_app.scanStatus == L"Verifying...") g_app.scanStatus.clear();
    }
    snapshotWriter.Submit(std::move(result->snapshot));

    RECT rect;

    GetClientRect(hWnd, &rect);
    ResizeOpenGLViewport(0, 0, rect.right, rect.bottom, g_app.projectionWidth);

    if (publishedFullRoot && IsWatchEnabled()) {
        if (auto batch = TakeWatcherBatch()) HandleWatcherBatch(*batch, false);
    }
    if (IsWatchEnabled() && !IsScanning() && g_app.watchCoordinator.Status() != WatcherStatus::Unavailable) {
        g_app.refreshScheduler.NoteScanPublished(g_app.directoryModel);
        if (g_app.refreshScheduler.State() == RefreshSchedulerState::Cooldown) {
            SetWatcherStatus(WatcherStatus::Cooldown);
        } else {
            SetWatcherStatus(TreeHasDirtyState() ? WatcherStatus::Dirty : WatcherStatus::WatchingActiveRoot);
        }
    }
    InvalidateRect(hWnd, nullptr, FALSE);
}

void manage_WM_SIZE(HWND hWnd, WPARAM wParam, LPARAM lParam)
{
    RECT rect;
    GetClientRect(hWnd, &rect);

    ResizeOpenGLViewport(0, 0, rect.right, rect.bottom, g_app.projectionWidth);

    drawScene();
}

bool UpdateHover(HWND window, LPARAM position)
{
    RECT rect;
    GetClientRect(window, &rect);
    if (!rect.right || !rect.bottom || !g_app.currentDirectory) {
        return false;
    }
    const double unitsPerPixel = g_app.projectionWidth / rect.right;
    const double x = (GET_X_LPARAM(position) - rect.right * 0.5) * unitsPerPixel;
    const double y = (rect.bottom * 0.5 - GET_Y_LPARAM(position)) * unitsPerPixel;
    double angle = atan2(x, y) * 180.0 / pi;
    if (angle < 0.0) {
        angle += 360.0;
    }
    const bool overChrome = GET_Y_LPARAM(position) >= rect.bottom - ChartMetrics::inspectorHeight ||
        (g_app.currentDirectory->Parent() && GET_X_LPARAM(position) < ChartMetrics::parentWidth && GET_Y_LPARAM(position) < ChartMetrics::parentHeight);
    DirectoryNode* hit = overChrome ? nullptr : g_app.radialRenderer.HitTest(*g_app.currentDirectory, sqrt(x * x + y * y), angle);
    if (hit == g_app.foundDirectory) {
        return false;
    }
    if (!g_app.foundDirectory && hit) {
        TRACKMOUSEEVENT tracking = {sizeof(tracking), TME_LEAVE, window, 0};
        TrackMouseEvent(&tracking);
    }
    g_app.foundDirectory = hit;
    return true;
}

void startup()
{
    DrawTreePieStartupScreen(g_app, WatcherStatusText());

    if (!startupRequested && !g_app.window.commandLine.empty() && !IsScanning()) {
        startupRequested = true;
        StartFullScan(!g_app.created);
    }
}
/* main window procedure */
LRESULT CALLBACK MainWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lRet = 1;
    PAINTSTRUCT ps;

    if (g_app.created && g_app.review.HandleInput(hWnd, uMsg, wParam, lParam)) {
        if (uMsg == WM_LBUTTONDOWN || uMsg == WM_LBUTTONUP) {
            pressedPath.clear();
            pressedWatch = false;
        }
        g_app.foundDirectory = nullptr;
        // Consume each button transition in its own UI frame, even when Windows
        // coalesces paints between the press and release.
        drawScene();
        InvalidateRect(hWnd, nullptr, FALSE); // Apply the scroll target on the following frame.
        return 0;
    }
    switch (uMsg) {

    case WM_CREATE:
        manage_WM_CREATE(hWnd);
        break;

    case WM_RBUTTONDOWN:
        if (g_app.created) {
            if (UpdateHover(hWnd, lParam)) {
                drawScene();
            }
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
    case WM_TIMER:
        if (wParam == TIMER_REVIEW_CLICK) {
            ApplyPendingReviewClick(hWnd);
            break;
        }
        if (wParam == TIMER_STARTUP_PROGRESS) {
            if (!g_app.created && g_app.scanCoordinator.Progress() && !IsIconic(hWnd)) {
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        }
        if (wParam == TIMER_WATCHER_BATCH) {
            if (verifyingFullRoot) break; // The watcher inbox bounds and merges events during verification.
            if (auto batch = TakeWatcherBatch()) {
                HandleWatcherBatch(*batch);
            }
            break;
        }
        if (wParam == TIMER_REFRESH_SCHEDULER) {
            HandleRefreshSchedulerTimer();
            break;
        }
        lRet = DefWindowProc(hWnd, uMsg, wParam, lParam);
        break;

    case WM_SIZE:
        g_app.radialRenderer.Resize();
        if (!g_app.created) {
            RECT rect;
            GetClientRect(hWnd, &rect);
            ResizeOpenGLViewport(0, 0, rect.right, rect.bottom, g_app.projectionWidth);
            startup();
        } else {
            manage_WM_SIZE(hWnd, wParam, lParam);
        }
        break;

    case WM_CLOSE:
        SaveTreePiePlacement(hWnd);
        DestroyWindow(hWnd);
        break;
    case WM_ENDSESSION:
        if (wParam) SaveTreePiePlacement(hWnd);
        break;

    case WM_DESTROY:
        StopActiveWatcher();
        {
            std::lock_guard<std::mutex> lock(resultDelivery);
            SupersedeActiveScan();
            MSG pending{};
            while (PeekMessage(&pending, hWnd, WM_COMPLETE, WM_COMPLETE, PM_REMOVE)) {
                delete reinterpret_cast<ScanResult*>(pending.lParam);
            }
        }
        g_app.scanCoordinator.Shutdown();
        g_app.radialRenderer.Release();
        g_app.review.Shutdown();
        ShutdownOpenGLView();
        if (g_app.window.hRC) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(g_app.window.hRC);
        }
        if (g_app.window.hDC) {
            ReleaseDC(hWnd, g_app.window.hDC);
        }

        PostQuitMessage(0);
        break;

    case WM_LBUTTONDOWN:
        if (g_app.created) {
            ApplyPendingReviewClick(hWnd);
            UpdateHover(hWnd, lParam);
            pressedWatch = OverWatchControl(hWnd, lParam);
            pressedPath = g_app.foundDirectory ? g_app.foundDirectory->FullPath() : L"";
        }
        break;
    case WM_LBUTTONUP:
        if (pressedWatch) {
            pressedWatch = false;
            if (OverWatchControl(hWnd, lParam)) ToggleWatchMode();
            break;
        }
        if (g_app.created && g_app.currentDirectory && g_app.currentDirectory->Parent() &&
            GET_X_LPARAM(lParam) >= 0 && GET_X_LPARAM(lParam) < ChartMetrics::parentWidth &&
            GET_Y_LPARAM(lParam) >= 0 && GET_Y_LPARAM(lParam) < ChartMetrics::parentHeight) {
            g_app.currentDirectory = g_app.currentDirectory->Parent();
            g_app.foundDirectory = nullptr;
            drawScene();
        } else if (g_app.created && !pressedPath.empty()) {
            UpdateHover(hWnd, lParam);
            if (g_app.foundDirectory && pressedPath == g_app.foundDirectory->FullPath()) {
                pendingReviewPath = pressedPath;
                if (!SetTimer(hWnd, TIMER_REVIEW_CLICK, GetDoubleClickTime(), nullptr))
                    ApplyPendingReviewClick(hWnd);
            }
        }
        pressedPath.clear();
        break;

    case WM_LBUTTONDBLCLK:
        if (g_app.created) {
            KillTimer(hWnd, TIMER_REVIEW_CLICK);
            pressedPath.clear();
            pendingReviewPath.clear();
            UpdateHover(hWnd, lParam);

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
        if (g_app.created && UpdateHover(hWnd, lParam)) {
            InvalidateRect(hWnd, nullptr, FALSE);
        }
        break;
    case WM_MOUSELEAVE:
        if (g_app.foundDirectory || !g_app.review.list.Rows().empty()) {
            g_app.foundDirectory = nullptr;
            InvalidateRect(hWnd, nullptr, FALSE);
        }
        break;
    case WM_KEYDOWN:
        switch (wParam) {
        case 'W':
            if (g_app.created && !(lParam & (1L << 30)) && !(GetKeyState(VK_CONTROL) & 0x8000))
                ToggleWatchMode();
            break;
        case VK_F5:

            // Process the F5 key.
            StartFullScan();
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
                    g_app.radialRenderer.Invalidate();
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
                    g_app.radialRenderer.Invalidate();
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

static VolumeSpace ReadVolumeSpace(const std::wstring& directory)
{
    ULARGE_INTEGER available{}, capacity{};
    if (!GetDiskFreeSpaceExW(directory.c_str(), &available, &capacity, nullptr)) return {};
    wchar_t mount[MAX_PATH]{};
    std::wstring label = directory.compare(0, 2, L"\\\\") == 0 ? L"Share" : L"Drive";
    if (GetVolumePathNameW(directory.c_str(), mount, _countof(mount)) &&
        wcslen(mount) == 3 && mount[1] == L':') {
        label.assign(mount, 2);
    }
    return {available.QuadPart, capacity.QuadPart, std::move(label)};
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
    } else {
        const std::wstring scanRoot =
            request->kind == ScanRequestKind::Subtree ? request->targetPath : request->rootPath;
        const std::wstring displayName =
            request->kind == ScanRequestKind::Subtree ? request->displayName : request->rootPath;
        std::wstring scanPath = ScannerPathFromRoot(scanRoot);
        auto identity = ResolveCacheIdentity(scanRoot);
        INT64 token = 0;
        if (identity.Eligible() && EnsurePrivateCacheDirectory(identity.directory)) {
            SnapshotStore store(identity.directory);
            token = store.BeginScan();
            if (request->trySnapshot) {
                auto tree = store.Load(identity.volumePath, scanRoot, *request->cancelFlag);
                if (tree.root && !request->cancelFlag->load()) {
                    auto cached = std::make_unique<ScanResult>();
                    cached->kind = request->kind;
                    cached->generation = request->generation;
                    cached->cached = true;
                    cached->volumeSpace = ReadVolumeSpace(ScannerPathFromRoot(request->rootPath));
                    cached->root = std::move(tree.root);
                    cached->pathIndex = DirectoryModel::BuildPathIndex(*cached->root);
                    cached->snapshot = {identity, tree.token, tree.captureTime, {}};
                    PostScanResult(*request, std::move(cached));
                }
            }
        }
        while (request->watcherReady.valid() && !request->cancelFlag->load() &&
               request->watcherReady.wait_for(std::chrono::milliseconds(50)) == std::future_status::timeout) {}
#ifdef TREEPIE_CACHE_TEST
        wchar_t session[33]{};
        if (GetEnvironmentVariableW(L"TREEPIE_TEST_SESSION",session,33)==32) {
            const auto name = std::wstring(L"Local\\TreePie-Verify-")+session;
            HANDLE gate = OpenEventW(SYNCHRONIZE,FALSE,name.c_str());
            if (gate) {
                while (!request->cancelFlag->load() && WaitForSingleObject(gate,50)==WAIT_TIMEOUT) {}
                CloseHandle(gate);
            }
        }
#endif
        DirectoryScanner scanner;
        std::wstring excluded;
        if (!identity.excludedRelative.empty()) excluded = scanPath + identity.excludedRelative;
        if (identity.excludeFilesOnly) excluded = excluded.empty() ? scanPath : excluded + L"\\";
        scanner.Scan(*result->root, scanPath, displayName, request->cancelFlag.get(), request->progress.get(),
                     &result->outcome, excluded, identity.excludeFilesOnly);
        result->volumeSpace = ReadVolumeSpace(ScannerPathFromRoot(request->rootPath));
        if (token && result->outcome == ScanOutcome::Complete && !request->cancelFlag->load()) {
            result->snapshot = {identity, token, static_cast<INT64>(std::time(nullptr)), SnapshotStore::Flatten(*result->root)};
        }
        result->targetMissing = result->outcome == ScanOutcome::Missing;
        if (request->kind == ScanRequestKind::FullRoot && !request->cancelFlag->load()) {
            if (request->progress) {
                request->progress->indexing.store(true, std::memory_order_relaxed);
            }
            result->pathIndex = DirectoryModel::BuildPathIndex(*result->root);
        }
        if (request->cancelFlag && request->cancelFlag->load()) {
            result->canceled = true;
            result->root.reset();
        }
    }

    PostScanResult(*request, std::move(result));

    return 0;
}

GLvoid drawScene(GLvoid)
{
    DrawTreePieScene(g_app, CurrentStatusText());
}

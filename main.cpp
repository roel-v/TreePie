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
#include "DirectoryNode.h"
#include "DirectoryScanner.h"
#include "OpenGLRadialRenderer.h"
#include "RadialLayout.h"
#include "Utf8.h"
#include "resource.h"
#include "main.h"        // Classi di winmain
#include "OpenfileBox.h" // Classi di winmain
#include "Watcher.h"

#include <boost/program_options.hpp>
#include <algorithm>
#include <atomic>
#include <cwctype>
#include <deque>
#include <filesystem>
#include <memory>
#include <system_error>
#include <unordered_map>
#include <vector>

bool DrawSplash();

/* Windows globals, defines, and prototypes */
WCHAR szAppName[] = L"TreePie";

#define SWAPBUFFERS SwapBuffers(gW.hDC)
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
struct StartupRootResult {
    bool shouldOpenPicker;
    bool watchEnabled;
    std::wstring root;
    std::wstring warning;
};

struct ParsedCommandLine {
    bool watchEnabled;
    std::vector<std::wstring> scanRoots;
    std::wstring warning;
};

enum class WatcherStatus {
    Disabled,
    EnabledPendingRoot,
    WatchingActiveRoot,
    Unavailable,
    Dirty,
    Cooldown,
    Suppressed
};

enum class RefreshSchedulerState {
    Idle,
    Pending,
    Refreshing,
    Cooldown,
    Suppressed
};

enum class ScanRequestKind {
    FullRoot,
    Subtree
};

struct ScanRequest {
    ScanRequestKind kind;
    unsigned long generation;
    std::wstring rootPath;
    std::wstring targetPath;
    std::wstring targetParentPath;
    std::wstring displayName;
    INT64 oldTargetSize;
    std::shared_ptr<std::atomic_bool> cancelFlag;
};

struct ScanResult {
    ScanRequestKind kind;
    unsigned long generation;
    std::unique_ptr<DirectoryNode> root;
    std::wstring rootPath;
    std::wstring targetPath;
    std::wstring targetParentPath;
    std::wstring status;
    INT64 oldTargetSize;
    bool targetMissing;
    bool canceled;
};

struct RefreshScheduler {
    RefreshSchedulerState state;
    std::deque<ULONGLONG> eventTicks;
    std::vector<std::wstring> pendingRepairPaths;
    unsigned long dirtyGeneration;
    int cooldownLevel;
    ULONGLONG quietUntilTick;
    bool uncertainDirty;
    bool repairOverflow;
    std::wstring suppressionReason;
};

bool IsDirectorySeparator(wchar_t character)
{
    return character == L'\\' || character == L'/';
}

std::wstring NormalizeSeparators(std::wstring path)
{
    std::replace(path.begin(), path.end(), L'/', L'\\');
    return path;
}

std::wstring TrimNonRootTrailingSeparators(std::wstring path)
{
    path = NormalizeSeparators(path);

    const std::wstring rootPath = std::filesystem::path(path).root_path().wstring();
    const size_t minimumLength = rootPath.empty() ? 0 : rootPath.size();
    while (path.size() > minimumLength && !path.empty() && IsDirectorySeparator(path.back())) {
        path.pop_back();
    }

    return path;
}

std::wstring NormalizeRootPath(const std::wstring& path)
{
    if (path.empty()) {
        return std::wstring();
    }

    std::error_code error;
    std::filesystem::path absolutePath = std::filesystem::absolute(std::filesystem::path(path), error);
    if (error) {
        absolutePath = std::filesystem::path(path);
    }

    return TrimNonRootTrailingSeparators(absolutePath.lexically_normal().wstring());
}

std::wstring DirectoryIndexKey(const std::wstring& path)
{
    std::wstring key = NormalizeRootPath(path);
    std::transform(key.begin(), key.end(), key.begin(), [](wchar_t character) {
        return static_cast<wchar_t>(std::towlower(character));
    });
    return key;
}

std::wstring ScannerPathFromRoot(const std::wstring& rootPath)
{
    std::wstring scanPath = rootPath;
    if (!scanPath.empty() && !IsDirectorySeparator(scanPath.back())) {
        scanPath.push_back(L'\\');
    }
    return scanPath;
}

bool IsExistingDirectory(const std::wstring& path)
{
    std::error_code error;
    const std::filesystem::path filesystemPath(path);
    return std::filesystem::exists(filesystemPath, error) && !error &&
           std::filesystem::is_directory(filesystemPath, error) && !error;
}

ParsedCommandLine ParseCommandLine()
{
    namespace po = boost::program_options;

    ParsedCommandLine result = {};
    int argumentCount = 0;
    LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (!arguments) {
        result.warning = L"Could not parse command line.";
        return result;
    }

    std::vector<std::wstring> tokens;
    tokens.reserve(argumentCount > 1 ? argumentCount - 1 : 0);
    for (int index = 1; index < argumentCount; ++index) {
        tokens.push_back(arguments[index]);
    }

    LocalFree(arguments);

    bool watchEnabled = false;
    po::options_description options("TreePie options");
    options.add_options()("watch", po::bool_switch(&watchEnabled), "enable filesystem watch mode")(
        "scan-root", po::wvalue<std::vector<std::wstring>>(), "directory to scan");

    po::positional_options_description positional;
    positional.add("scan-root", -1);

    try {
        po::variables_map parsed;
        po::store(po::wcommand_line_parser(tokens).options(options).positional(positional).run(), parsed);
        po::notify(parsed);

        if (parsed.count("scan-root") != 0) {
            result.scanRoots = parsed["scan-root"].as<std::vector<std::wstring>>();
        }
        result.watchEnabled = watchEnabled;
    } catch (const po::error&) {
        result.warning = L"Invalid command line; choose a folder to scan.";
    }

    return result;
}

StartupRootResult ResolveStartupRoot()
{
    StartupRootResult result = {};
    result.shouldOpenPicker = true;

    const ParsedCommandLine parsed = ParseCommandLine();
    if (!parsed.warning.empty()) {
        result.warning = parsed.warning;
        return result;
    }
    result.watchEnabled = parsed.watchEnabled;

    if (parsed.scanRoots.empty()) {
        return result;
    }

    if (parsed.scanRoots.size() > 1) {
        result.warning = L"Multiple scan roots are not supported; choose one folder to scan.";
        return result;
    }

    const std::wstring normalizedRoot = NormalizeRootPath(parsed.scanRoots.front());
    if (!IsExistingDirectory(normalizedRoot)) {
        result.warning = L"Scan root does not exist or is not a directory; choose a folder to scan.";
        return result;
    }

    result.shouldOpenPicker = false;
    result.root = normalizedRoot;
    return result;
}

DirectoryNode* RootDirectory();
void RebuildDirectoryPathIndex();
bool StartSubtreeScan(DirectoryNode* targetDirectory);
bool ApplyKnownDirectoryDelete(DirectoryNode* targetDirectory, const std::wstring& status, bool redraw);
void DebugValidateTreeState(const wchar_t* context);
} // namespace

std::unique_ptr<DirectoryNode> g_rootDirectory(new DirectoryNode());
DirectoryNode* g_foundDirectory = 0;
DirectoryNode* g_currentDirectory = g_rootDirectory.get();
DirectoryScanner g_directoryScanner;
OpenGLRadialRenderer g_radialRenderer;
HANDLE ghThread = 0;
bool gScanning = false;
unsigned long g_activeScanGeneration = 0;
std::wstring g_scanStatus;
bool g_watchEnabled = false;
WatcherStatus g_watcherStatus = WatcherStatus::Disabled;
unsigned long g_activeWatcherGeneration = 0;
std::wstring g_activeWatcherRoot;
RefreshScheduler g_refreshScheduler = {RefreshSchedulerState::Idle, std::deque<ULONGLONG>(), std::vector<std::wstring>(),
                                       0, 0, 0, false, false, std::wstring()};
ScanRequestKind g_activeScanKind = ScanRequestKind::FullRoot;
std::shared_ptr<std::atomic_bool> g_activeCancelFlag;
winmain gW;

namespace {
std::unordered_map<std::wstring, DirectoryNode*> g_directoryPathIndex;

const ULONGLONG kSchedulerWindowMilliseconds = 10000;
const size_t kSchedulerStormEventThreshold = 20;
const ULONGLONG kSchedulerPendingQuietMilliseconds = 2000;
const ULONGLONG kSchedulerFirstCooldownMilliseconds = 30000;
const ULONGLONG kSchedulerSecondCooldownMilliseconds = 120000;
const size_t kMaxPartialRepairsPerCycle = 1;

void SetWatchMode(bool enabled)
{
    g_watchEnabled = enabled;
    g_watcherStatus = enabled ? WatcherStatus::EnabledPendingRoot : WatcherStatus::Disabled;
}

std::wstring WatcherStatusText()
{
    if (!g_watchEnabled && g_watcherStatus == WatcherStatus::Disabled) {
        return std::wstring();
    }

    switch (g_watcherStatus) {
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
    if (gW.hWnd) {
        KillTimer(gW.hWnd, TIMER_REFRESH_SCHEDULER);
    }
}

void ScheduleRefreshSchedulerTimer(ULONGLONG now)
{
    if (!gW.hWnd || g_refreshScheduler.quietUntilTick == 0) {
        return;
    }

    ULONGLONG delay = g_refreshScheduler.quietUntilTick > now ? g_refreshScheduler.quietUntilTick - now : 1;
    if (delay > USER_TIMER_MAXIMUM) {
        delay = USER_TIMER_MAXIMUM;
    }
    SetTimer(gW.hWnd, TIMER_REFRESH_SCHEDULER, static_cast<UINT>(delay), NULL);
}

ULONGLONG CurrentCooldownMilliseconds()
{
    return g_refreshScheduler.cooldownLevel <= 1 ? kSchedulerFirstCooldownMilliseconds
                                                 : kSchedulerSecondCooldownMilliseconds;
}

std::wstring SchedulerStatusText()
{
    const ULONGLONG now = SchedulerNow();
    switch (g_refreshScheduler.state) {
    case RefreshSchedulerState::Idle:
        return std::wstring();
    case RefreshSchedulerState::Pending:
        return L"refresh: pending";
    case RefreshSchedulerState::Refreshing:
        return L"refresh: scanning";
    case RefreshSchedulerState::Cooldown:
        if (g_refreshScheduler.quietUntilTick > now) {
            return L"refresh: cooldown " + FormatSeconds(g_refreshScheduler.quietUntilTick - now);
        }
        return L"refresh: cooldown";
    case RefreshSchedulerState::Suppressed:
        return L"refresh: suppressed; press F5";
    }

    return std::wstring();
}

DirectoryNode* RootDirectory()
{
    return g_rootDirectory.get();
}

void AddDirectoryToPathIndex(DirectoryNode& node)
{
    g_directoryPathIndex[DirectoryIndexKey(node.FullPath())] = &node;

    const size_t childCount = node.ChildCount();
    for (size_t index = 0; index < childCount; ++index) {
        DirectoryNode* child = node.ChildAt(index);
        if (child) {
            AddDirectoryToPathIndex(*child);
        }
    }
}

void RebuildDirectoryPathIndex()
{
    g_directoryPathIndex.clear();
    DirectoryNode* root = RootDirectory();
    if (root) {
        AddDirectoryToPathIndex(*root);
    }
}

bool IsSameOrDescendantPath(const std::wstring& pathKey, const std::wstring& ancestorKey)
{
    if (pathKey == ancestorKey) {
        return true;
    }
    if (ancestorKey.empty() || pathKey.size() <= ancestorKey.size()) {
        return false;
    }
    if (pathKey.compare(0, ancestorKey.size(), ancestorKey) != 0) {
        return false;
    }
    if (IsDirectorySeparator(ancestorKey.back())) {
        return true;
    }
    return IsDirectorySeparator(pathKey[ancestorKey.size()]);
}

bool IsInsideActiveRoot(const std::wstring& path)
{
    DirectoryNode* root = RootDirectory();
    if (!root) {
        return false;
    }

    return IsSameOrDescendantPath(DirectoryIndexKey(path), DirectoryIndexKey(root->FullPath()));
}

DirectoryNode* FindIndexedDirectory(const std::wstring& path)
{
    const std::unordered_map<std::wstring, DirectoryNode*>::iterator found =
        g_directoryPathIndex.find(DirectoryIndexKey(path));
    return found == g_directoryPathIndex.end() ? 0 : found->second;
}

DirectoryNode* FindNearestIndexedDirectory(const std::wstring& path)
{
    std::filesystem::path candidate(NormalizeRootPath(path));
    while (!candidate.empty()) {
        const std::wstring candidatePath = NormalizeRootPath(candidate.wstring());
        if (!IsInsideActiveRoot(candidatePath)) {
            return 0;
        }

        DirectoryNode* indexedDirectory = FindIndexedDirectory(candidatePath);
        if (indexedDirectory) {
            return indexedDirectory;
        }

        const std::filesystem::path parent = candidate.parent_path();
        if (parent == candidate) {
            break;
        }
        candidate = parent;
    }

    return 0;
}

bool IsNodeInSubtree(DirectoryNode* node, DirectoryNode* subtreeRoot)
{
    for (DirectoryNode* current = node; current; current = current->Parent()) {
        if (current == subtreeRoot) {
            return true;
        }
    }

    return false;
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

bool RecomputeAggregateDirtyState(DirectoryNode& node)
{
    bool descendantDirty = false;
    const size_t childCount = node.ChildCount();
    for (size_t index = 0; index < childCount; ++index) {
        DirectoryNode* child = node.ChildAt(index);
        if (child && RecomputeAggregateDirtyState(*child)) {
            descendantDirty = true;
        }
    }

    node.SetAggregateDirty(descendantDirty);
    return node.IsDirectDirty() || descendantDirty;
}

void RefreshAggregateDirtyState()
{
    DirectoryNode* root = RootDirectory();
    if (root) {
        RecomputeAggregateDirtyState(*root);
    }
}

void MarkDirectoryDirectDirty(DirectoryNode* directory)
{
    if (!directory) {
        return;
    }

    directory->SetDirectDirty(true);
    for (DirectoryNode* ancestor = directory->Parent(); ancestor; ancestor = ancestor->Parent()) {
        ancestor->SetAggregateDirty(true);
    }
}

bool MarkNearestDirectoryDirtyFromPath(const std::wstring& path)
{
    DirectoryNode* directory = FindNearestIndexedDirectory(path);
    if (!directory) {
        return false;
    }

    MarkDirectoryDirectDirty(directory);
    return true;
}

void ClearDirtySubtree(DirectoryNode* directory)
{
    if (!directory) {
        return;
    }

    directory->ClearDirtyRecursive();
    RefreshAggregateDirtyState();
    DebugValidateTreeState(L"clear dirty subtree");
}

void ClearAllDirtyState()
{
    DirectoryNode* root = RootDirectory();
    if (root) {
        root->ClearDirtyRecursive();
        DebugValidateTreeState(L"clear all dirty state");
    }
}

void MarkRootDirectoryDirty()
{
    MarkDirectoryDirectDirty(RootDirectory());
}

void MarkSchedulerUncertainDirty()
{
    g_refreshScheduler.uncertainDirty = true;
    g_refreshScheduler.pendingRepairPaths.clear();
}

bool TreeHasDirtyState()
{
    DirectoryNode* root = RootDirectory();
    return root && (root->IsDirectDirty() || root->IsAggregateDirty());
}

#ifdef _DEBUG
void DebugReportConsistencyIssue(const wchar_t* context, const wchar_t* message)
{
    OutputDebugStringW(L"TreePie consistency check failed");
    if (context && context[0] != L'\0') {
        OutputDebugStringW(L" [");
        OutputDebugStringW(context);
        OutputDebugStringW(L"]");
    }
    OutputDebugStringW(L": ");
    OutputDebugStringW(message);
    OutputDebugStringW(L"\n");
}

bool DebugValidateNodeRecursive(DirectoryNode& node, DirectoryNode* expectedParent, const wchar_t* context,
                                bool& subtreeDirty, size_t& nodeCount)
{
    bool valid = true;
    ++nodeCount;

    if (node.Parent() != expectedParent) {
        DebugReportConsistencyIssue(context, L"parent pointer mismatch");
        valid = false;
    }

    const std::wstring pathKey = DirectoryIndexKey(node.FullPath());
    const std::unordered_map<std::wstring, DirectoryNode*>::const_iterator indexedNode =
        g_directoryPathIndex.find(pathKey);
    if (indexedNode == g_directoryPathIndex.end() || indexedNode->second != &node) {
        DebugReportConsistencyIssue(context, L"path index does not point at node");
        valid = false;
    }

    bool descendantDirty = false;
    const size_t childCount = node.ChildCount();
    for (size_t index = 0; index < childCount; ++index) {
        DirectoryNode* child = node.ChildAt(index);
        if (!child) {
            DebugReportConsistencyIssue(context, L"null child pointer");
            valid = false;
            continue;
        }

        bool childSubtreeDirty = false;
        valid = DebugValidateNodeRecursive(*child, &node, context, childSubtreeDirty, nodeCount) && valid;
        descendantDirty = descendantDirty || childSubtreeDirty;
    }

    if (node.IsAggregateDirty() != descendantDirty) {
        DebugReportConsistencyIssue(context, L"aggregate dirty state mismatch");
        valid = false;
    }

    subtreeDirty = node.IsDirectDirty() || descendantDirty;
    return valid;
}

void DebugValidateTreeState(const wchar_t* context)
{
    DirectoryNode* root = RootDirectory();
    if (!root) {
        return;
    }

    bool valid = true;
    bool subtreeDirty = false;
    size_t nodeCount = 0;
    valid = DebugValidateNodeRecursive(*root, 0, context, subtreeDirty, nodeCount) && valid;

    if (nodeCount != g_directoryPathIndex.size()) {
        DebugReportConsistencyIssue(context, L"path index count differs from tree node count");
        valid = false;
    }

    for (std::unordered_map<std::wstring, DirectoryNode*>::const_iterator entry = g_directoryPathIndex.begin();
         entry != g_directoryPathIndex.end(); ++entry) {
        if (!entry->second) {
            DebugReportConsistencyIssue(context, L"path index contains null node");
            valid = false;
            continue;
        }
        if (!IsNodeInSubtree(entry->second, root)) {
            DebugReportConsistencyIssue(context, L"path index node is outside root");
            valid = false;
        }
        if (entry->first != DirectoryIndexKey(entry->second->FullPath())) {
            DebugReportConsistencyIssue(context, L"path index key does not match node full path");
            valid = false;
        }
    }

    if (g_currentDirectory && !IsNodeInSubtree(g_currentDirectory, root)) {
        DebugReportConsistencyIssue(context, L"current directory is outside root");
        valid = false;
    }
    if (g_foundDirectory && !IsNodeInSubtree(g_foundDirectory, root)) {
        DebugReportConsistencyIssue(context, L"found directory is outside root");
        valid = false;
    }

    if (!valid) {
        OutputDebugStringW(L"TreePie consistency check completed with failures\n");
    }
}
#else
void DebugValidateTreeState(const wchar_t*)
{
}
#endif

bool QueuePartialRepairCandidate(DirectoryNode* directory)
{
    if (!directory || directory == RootDirectory() || g_refreshScheduler.uncertainDirty ||
        g_refreshScheduler.repairOverflow) {
        return false;
    }

    const std::wstring candidateKey = DirectoryIndexKey(directory->FullPath());
    for (std::vector<std::wstring>::const_iterator existing = g_refreshScheduler.pendingRepairPaths.begin();
         existing != g_refreshScheduler.pendingRepairPaths.end(); ++existing) {
        if (IsSameOrDescendantPath(candidateKey, *existing)) {
            return true;
        }
    }

    for (std::vector<std::wstring>::iterator existing = g_refreshScheduler.pendingRepairPaths.begin();
         existing != g_refreshScheduler.pendingRepairPaths.end();) {
        if (IsSameOrDescendantPath(*existing, candidateKey)) {
            existing = g_refreshScheduler.pendingRepairPaths.erase(existing);
        } else {
            ++existing;
        }
    }

    if (g_refreshScheduler.pendingRepairPaths.size() >= kMaxPartialRepairsPerCycle) {
        g_refreshScheduler.pendingRepairPaths.clear();
        g_refreshScheduler.repairOverflow = true;
        return false;
    }

    g_refreshScheduler.pendingRepairPaths.push_back(candidateKey);
    return true;
}

void PruneSchedulerEventTicks(ULONGLONG now)
{
    while (!g_refreshScheduler.eventTicks.empty() &&
           now - g_refreshScheduler.eventTicks.front() > kSchedulerWindowMilliseconds) {
        g_refreshScheduler.eventTicks.pop_front();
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
        g_refreshScheduler.eventTicks.push_back(now);
    }
    PruneSchedulerEventTicks(now);
    return g_refreshScheduler.eventTicks.size();
}

void EnterSchedulerSuppression(const std::wstring& reason)
{
    g_refreshScheduler.state = RefreshSchedulerState::Suppressed;
    g_refreshScheduler.eventTicks.clear();
    g_refreshScheduler.pendingRepairPaths.clear();
    g_refreshScheduler.quietUntilTick = 0;
    g_refreshScheduler.uncertainDirty = true;
    g_refreshScheduler.repairOverflow = false;
    g_refreshScheduler.suppressionReason = reason;
    g_watcherStatus = WatcherStatus::Suppressed;
    g_scanStatus = reason.empty() ? L"Auto refresh paused; press F5 to rescan." : reason;
    KillRefreshSchedulerTimer();
}

void EnterSchedulerCooldown(ULONGLONG now)
{
    if (g_refreshScheduler.cooldownLevel >= 2) {
        EnterSchedulerSuppression(L"Auto refresh paused after repeated filesystem churn; press F5 to rescan.");
        return;
    }

    ++g_refreshScheduler.cooldownLevel;
    g_refreshScheduler.state = RefreshSchedulerState::Cooldown;
    g_refreshScheduler.eventTicks.clear();
    g_refreshScheduler.pendingRepairPaths.clear();
    g_refreshScheduler.quietUntilTick = now + CurrentCooldownMilliseconds();
    g_refreshScheduler.uncertainDirty = true;
    g_watcherStatus = WatcherStatus::Cooldown;
    g_scanStatus = L"Filesystem churn detected; refresh cooldown active.";
    ScheduleRefreshSchedulerTimer(now);
}

void ExtendSchedulerCooldown(ULONGLONG now)
{
    g_refreshScheduler.quietUntilTick = now + CurrentCooldownMilliseconds();
    g_watcherStatus = WatcherStatus::Cooldown;
    ScheduleRefreshSchedulerTimer(now);
}

void EnterSchedulerPending(ULONGLONG now)
{
    if (g_refreshScheduler.state == RefreshSchedulerState::Suppressed ||
        g_refreshScheduler.state == RefreshSchedulerState::Cooldown) {
        return;
    }

    g_refreshScheduler.state = gScanning ? RefreshSchedulerState::Refreshing : RefreshSchedulerState::Pending;
    g_refreshScheduler.quietUntilTick = now + kSchedulerPendingQuietMilliseconds;
    g_watcherStatus = WatcherStatus::Dirty;
    ScheduleRefreshSchedulerTimer(now);
}

bool AccountWatcherBatchForScheduler(const WatcherEventBatch& batch)
{
    const ULONGLONG now = SchedulerNow();
    ++g_refreshScheduler.dirtyGeneration;

    if (g_refreshScheduler.state == RefreshSchedulerState::Suppressed) {
        g_watcherStatus = WatcherStatus::Suppressed;
        return false;
    }

    const size_t rollingEventCount = AddSchedulerEventPressure(WatcherBatchPressure(batch), now);
    if (rollingEventCount > kSchedulerStormEventThreshold) {
        EnterSchedulerCooldown(now);
        return false;
    }

    if (g_refreshScheduler.state == RefreshSchedulerState::Cooldown) {
        ExtendSchedulerCooldown(now);
        return false;
    }

    EnterSchedulerPending(now);
    return true;
}

bool TryStartPendingPartialRefresh()
{
    if (gScanning || g_refreshScheduler.state != RefreshSchedulerState::Pending) {
        return false;
    }

    if (g_refreshScheduler.uncertainDirty || g_refreshScheduler.repairOverflow) {
        g_refreshScheduler.pendingRepairPaths.clear();
        g_scanStatus = g_refreshScheduler.repairOverflow ? L"Too many dirty directories; press F5 to rescan."
                                                         : L"Filesystem changes uncertain; press F5 to rescan.";
        return false;
    }

    std::vector<DirectoryNode*> repairTargets;
    for (std::vector<std::wstring>::const_iterator path = g_refreshScheduler.pendingRepairPaths.begin();
         path != g_refreshScheduler.pendingRepairPaths.end(); ++path) {
        DirectoryNode* target = FindIndexedDirectory(*path);
        if (!target || target == RootDirectory()) {
            MarkSchedulerUncertainDirty();
            g_scanStatus = L"Filesystem changes uncertain; press F5 to rescan.";
            return false;
        }

        repairTargets.push_back(target);
    }

    if (repairTargets.empty()) {
        return false;
    }
    if (repairTargets.size() > kMaxPartialRepairsPerCycle) {
        g_refreshScheduler.pendingRepairPaths.clear();
        g_refreshScheduler.repairOverflow = true;
        g_scanStatus = L"Too many dirty directories; press F5 to rescan.";
        return false;
    }

    DirectoryNode* target = repairTargets.front();
    g_refreshScheduler.pendingRepairPaths.clear();
    if (StartSubtreeScan(target)) {
        return true;
    }

    MarkSchedulerUncertainDirty();
    g_scanStatus = L"Could not start partial refresh; press F5 to rescan.";
    return false;
}

void ResetRefreshSchedulerAfterFullPublish()
{
    g_refreshScheduler.state = RefreshSchedulerState::Idle;
    g_refreshScheduler.eventTicks.clear();
    g_refreshScheduler.pendingRepairPaths.clear();
    g_refreshScheduler.dirtyGeneration = 0;
    g_refreshScheduler.cooldownLevel = 0;
    g_refreshScheduler.quietUntilTick = 0;
    g_refreshScheduler.uncertainDirty = false;
    g_refreshScheduler.repairOverflow = false;
    g_refreshScheduler.suppressionReason.clear();
    KillRefreshSchedulerTimer();
}

void NoteScanStartedForScheduler()
{
    if (!g_watchEnabled || g_refreshScheduler.state == RefreshSchedulerState::Suppressed) {
        return;
    }

    g_refreshScheduler.state = RefreshSchedulerState::Refreshing;
    g_refreshScheduler.quietUntilTick = 0;
    KillRefreshSchedulerTimer();
}

void HandleRefreshSchedulerTimer()
{
    const ULONGLONG now = SchedulerNow();
    if (g_refreshScheduler.quietUntilTick != 0 && now < g_refreshScheduler.quietUntilTick) {
        ScheduleRefreshSchedulerTimer(now);
        return;
    }

    if (g_refreshScheduler.state == RefreshSchedulerState::Pending ||
        g_refreshScheduler.state == RefreshSchedulerState::Refreshing) {
        if (g_refreshScheduler.state == RefreshSchedulerState::Refreshing && gScanning) {
            g_refreshScheduler.quietUntilTick = now + kSchedulerPendingQuietMilliseconds;
            ScheduleRefreshSchedulerTimer(now);
            return;
        }

        if (g_refreshScheduler.state == RefreshSchedulerState::Pending && TryStartPendingPartialRefresh()) {
            drawScene();
            return;
        }

        g_refreshScheduler.state = RefreshSchedulerState::Idle;
        g_refreshScheduler.quietUntilTick = 0;
        g_watcherStatus = WatcherStatus::Dirty;
        if (g_scanStatus.empty()) {
            g_scanStatus = L"Filesystem changes detected.";
        }
        KillRefreshSchedulerTimer();
        drawScene();
        return;
    }

    if (g_refreshScheduler.state == RefreshSchedulerState::Cooldown) {
        g_refreshScheduler.state = RefreshSchedulerState::Idle;
        g_refreshScheduler.quietUntilTick = 0;
        g_watcherStatus = WatcherStatus::Dirty;
        g_scanStatus = L"Refresh cooldown ended; press F5 to rescan.";
        KillRefreshSchedulerTimer();
        drawScene();
    }
}

bool SchedulerAllowsKnownDeleteRepair()
{
    if (gScanning) {
        return false;
    }

    switch (g_refreshScheduler.state) {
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
    if (g_refreshScheduler.state == RefreshSchedulerState::Pending) {
        g_refreshScheduler.state = RefreshSchedulerState::Idle;
        g_refreshScheduler.quietUntilTick = 0;
        g_refreshScheduler.pendingRepairPaths.clear();
        KillRefreshSchedulerTimer();
    }
}

void NoteSubtreeRefreshPublishedForScheduler()
{
    if (g_refreshScheduler.state != RefreshSchedulerState::Refreshing) {
        return;
    }

    const ULONGLONG now = SchedulerNow();
    if (!g_refreshScheduler.pendingRepairPaths.empty() && !g_refreshScheduler.uncertainDirty &&
        !g_refreshScheduler.repairOverflow) {
        g_refreshScheduler.state = RefreshSchedulerState::Pending;
        g_refreshScheduler.quietUntilTick = now + kSchedulerPendingQuietMilliseconds;
        ScheduleRefreshSchedulerTimer(now);
        return;
    }

    g_refreshScheduler.state = RefreshSchedulerState::Idle;
    g_refreshScheduler.quietUntilTick = 0;
    KillRefreshSchedulerTimer();
}

void StopActiveWatcher()
{
    StopDirectoryWatcher();
    g_activeWatcherRoot.clear();
    ++g_activeWatcherGeneration;
    ResetRefreshSchedulerAfterFullPublish();
    g_watcherStatus = g_watchEnabled ? WatcherStatus::EnabledPendingRoot : WatcherStatus::Disabled;
}

void StartWatcherForPublishedRoot()
{
    if (!g_watchEnabled) {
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
        g_watcherStatus = WatcherStatus::Unavailable;
        g_scanStatus = L"Filesystem watch unavailable.";
        return;
    }

    if (IsDirectoryWatcherRunning() && DirectoryIndexKey(rootPath) == DirectoryIndexKey(g_activeWatcherRoot)) {
        g_watcherStatus = WatcherStatus::WatchingActiveRoot;
        return;
    }

    StopDirectoryWatcher();
    g_activeWatcherRoot = rootPath;
    const unsigned long watcherGeneration = ++g_activeWatcherGeneration;
    if (StartDirectoryWatcher(gW.hWnd, WM_WATCHER_BATCH, rootPath, watcherGeneration)) {
        g_watcherStatus = WatcherStatus::WatchingActiveRoot;
    } else {
        g_activeWatcherRoot.clear();
        g_watcherStatus = WatcherStatus::Unavailable;
        g_scanStatus = L"Filesystem watch unavailable.";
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
    if (batch.generation != g_activeWatcherGeneration ||
        DirectoryIndexKey(batch.rootPath) != DirectoryIndexKey(g_activeWatcherRoot)) {
        return;
    }

    if (batch.runtimeFailure) {
        StopDirectoryWatcher();
        g_activeWatcherRoot.clear();
        ++g_activeWatcherGeneration;
        MarkRootDirectoryDirty();
        MarkSchedulerUncertainDirty();
        KillRefreshSchedulerTimer();
        g_watcherStatus = WatcherStatus::Unavailable;
        g_scanStatus = L"Filesystem watch stopped; press F5 to rescan.";
        DebugValidateTreeState(L"watcher runtime failure");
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
            if (g_refreshScheduler.state == RefreshSchedulerState::Cooldown) {
                g_watcherStatus = WatcherStatus::Cooldown;
            } else {
                g_watcherStatus = TreeHasDirtyState() ? WatcherStatus::Dirty : WatcherStatus::WatchingActiveRoot;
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
        if (g_refreshScheduler.state == RefreshSchedulerState::Suppressed) {
            g_watcherStatus = WatcherStatus::Suppressed;
            g_scanStatus = L"Auto refresh paused; press F5 to rescan.";
        } else if (g_refreshScheduler.state == RefreshSchedulerState::Cooldown) {
            g_watcherStatus = WatcherStatus::Cooldown;
            g_scanStatus = L"Filesystem churn detected; refresh cooldown active.";
        } else {
            g_watcherStatus = WatcherStatus::Dirty;
            g_scanStatus =
                uncertain ? L"Filesystem changes uncertain; press F5 to rescan." : L"Filesystem changes detected.";
        }
        DebugValidateTreeState(L"watcher batch");
        drawScene();
    }
}
} // namespace

// double gnStartAngle=0.;
double pi = 3.141592654;
bool gbCreate = FALSE;
bool gbAnimate = FALSE;

GLuint base;

const double SPLASH_CENTER_X = 14.3851289749145;
const double SPLASH_CENTER_Y = -0.5;
const double SPLASH_CENTER_Z = 2.91845142841339;
const GLfloat SPLASH_ROTATION_DEGREES = -45.0f;
double g_projectionWidth = 6.0;

namespace {
bool StartFullScan();
bool StartSubtreeScan(DirectoryNode* targetDirectory);

void CloseScanThreadHandle()
{
    if (ghThread) {
        CloseHandle(ghThread);
        ghThread = 0;
    }
}

void SupersedeActiveScan()
{
    if (g_activeCancelFlag) {
        g_activeCancelFlag->store(true);
    }
    CloseScanThreadHandle();
    gScanning = false;
}

bool StartScanRequest(std::unique_ptr<ScanRequest> request, const std::wstring& status)
{
    if (gW.commandLine.empty()) {
        g_scanStatus = L"No folder selected.";
        return false;
    }

    SupersedeActiveScan();

    request->generation = ++g_activeScanGeneration;
    request->cancelFlag = std::make_shared<std::atomic_bool>(false);
    g_activeCancelFlag = request->cancelFlag;
    g_activeScanKind = request->kind;
    g_scanStatus = status;
    g_foundDirectory = 0;
    gScanning = true;
    NoteScanStartedForScheduler();

    DWORD threadId = 0;
    HANDLE thread = CreateThread(NULL, 0, createObjects, request.get(), 0, &threadId);
    if (!thread) {
        request->cancelFlag->store(true);
        g_activeCancelFlag.reset();
        gScanning = false;
        g_scanStatus = L"Could not start refresh.";
        return false;
    }

    ghThread = thread;
    request.release();
    return true;
}

bool StartFullScan()
{
    std::unique_ptr<ScanRequest> request(new ScanRequest());
    request->kind = ScanRequestKind::FullRoot;
    request->rootPath = NormalizeRootPath(gW.commandLine);
    request->targetPath = request->rootPath;
    request->targetParentPath.clear();
    request->displayName = request->rootPath;
    request->oldTargetSize = RootDirectory() ? RootDirectory()->Size() : 0;
    gW.commandLine = request->rootPath;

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
    request->rootPath = NormalizeRootPath(gW.commandLine);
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

    if (IsNodeInSubtree(g_currentDirectory, targetDirectory)) {
        g_currentDirectory = parent;
    }
    if (IsNodeInSubtree(g_foundDirectory, targetDirectory)) {
        g_foundDirectory = 0;
    }

    const INT64 removedSize = targetDirectory->Size();
    parent->PropagateSizeDelta(-removedSize);
    if (!parent->RemoveChild(targetDirectory)) {
        return StartFullScan();
    }

    parent->SortChildrenBySize();
    RebuildDirectoryPathIndex();
    RefreshAggregateDirtyState();
    DebugValidateTreeState(L"known directory delete");
    g_scanStatus = status;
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
                g_refreshScheduler.state = RefreshSchedulerState::Idle;
                g_refreshScheduler.quietUntilTick = 0;
                KillRefreshSchedulerTimer();
                g_watcherStatus = WatcherStatus::Dirty;
                g_scanStatus = L"Partial refresh failed; press F5 to rescan.";
            }
            return;
        }

        DirectoryNode* target = FindIndexedDirectory(result.targetPath);
        DirectoryNode* parent = FindIndexedDirectory(result.targetParentPath);
        if (!target || !parent) {
            StartFullScan();
            return;
        }

        const bool currentWasInsideTarget = IsNodeInSubtree(g_currentDirectory, target);
        const bool foundWasInsideTarget = IsNodeInSubtree(g_foundDirectory, target);
        DirectoryNode* replacement = parent->ReplaceChild(target, std::move(result.root));
        if (!replacement) {
            StartFullScan();
            return;
        }

        const INT64 sizeDelta = replacement->Size() - result.oldTargetSize;
        parent->PropagateSizeDelta(sizeDelta);
        parent->SortChildrenBySize();

        if (currentWasInsideTarget) {
            g_currentDirectory = replacement;
        }
        if (foundWasInsideTarget) {
            g_foundDirectory = 0;
        }

        RebuildDirectoryPathIndex();
        RefreshAggregateDirtyState();
        DebugValidateTreeState(L"subtree publish");
        g_scanStatus = L"Subtree refreshed.";
        NoteSubtreeRefreshPublishedForScheduler();
        return;
    }

    g_rootDirectory = std::move(result.root);
    g_currentDirectory = RootDirectory();
    g_foundDirectory = 0;
    RebuildDirectoryPathIndex();
    ClearAllDirtyState();
    ResetRefreshSchedulerAfterFullPublish();
    DebugValidateTreeState(L"full publish");
    gbCreate = true;

    if (!result.status.empty()) {
        g_scanStatus = result.status;
    } else if (g_scanStatus == L"Scanning...") {
        g_scanStatus.clear();
    }

    StartWatcherForPublishedRoot();
}

std::wstring CurrentStatusText()
{
    DirectoryNode* currentDirectory = g_currentDirectory ? g_currentDirectory : RootDirectory();
    std::wstring status = L"current root: '";
    if (currentDirectory) {
        status += currentDirectory->FullPath();
    }
    status += L"'";

    AppendStatusPart(status, g_scanStatus);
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

    oldfont = (HFONT)SelectObject(gW.hDC, font); // Selects The Font We Want
    wglUseFontBitmaps(gW.hDC, 32, 96, base);     // Builds 96 Characters Starting At Character 32
    SelectObject(gW.hDC, oldfont);               // Selects The Font We Want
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
    HFONT oldfont = (HFONT)SelectObject(gW.hDC, font);

    const std::wstring wideText = U2W(text);
    GetTextExtentPoint32W(gW.hDC, wideText.c_str(), static_cast<int>(wideText.size()), &size);

    SelectObject(gW.hDC, oldfont);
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

    const double textWidth = MeasureTextWidth(text) * g_projectionWidth / viewport[2];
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

    gW.hInst = hInstance;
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
    gW.hWnd = CreateWindowW(szAppName, L"TreePie - http://treepie.sf.net",
                            WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                            WIDTH, HEIGHT, NULL, NULL, hInstance, NULL);

    // win ?
    if (!gW.hWnd) {
        return FALSE;
    }

    SendMessage(gW.hWnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hLargeIcon));
    SendMessage(gW.hWnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmallIcon));

    const StartupRootResult startupRoot = ResolveStartupRoot();
    SetWatchMode(startupRoot.watchEnabled);
    g_scanStatus = startupRoot.warning;
    if (!startupRoot.root.empty()) {
        gW.commandLine = startupRoot.root;
    } else if (startupRoot.shouldOpenPicker) {
        CBrowseForFolder sb(gW.hWnd, 0, L"TreePie.sf.net:\n Choose a folder or a drive to scan:");
        sb.SetFlags(BIF_RETURNONLYFSDIRS | BIF_STATUSTEXT);
        sb.SetSelection(std::wstring());
        if (sb.SelectFolder()) {
            gW.commandLine = NormalizeRootPath(sb.GetSelectedFolder());
        } else {
            PostQuitMessage(0);
        }
    }

    /*gW.hStatusWnd = CreateWindow(STATUSCLASSNAME,"",
    WS_CHILD|WS_VISIBLE,0,0,0,0,gW.hWnd,NULL,hInstance,NULL);
    */
    /* show and update main window */
    ShowWindow(gW.hWnd, nCmdShow);
    InitCommonControls();
    UpdateWindow(gW.hWnd);
    // complicate loop to support animation (still not implemented)
    do {
        while (gbAnimate && PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE) == TRUE) {
            if (GetMessage(&msg, NULL, 0, 0)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            } else {
                return TRUE;
            }
        }
        while (!gbAnimate && GetMessage(&msg, NULL, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (gbAnimate && gbCreate) {
            drawScene();
        }
    } while (gbAnimate);
    return 0;
}

void manage_WM_CREATE(HWND hWnd)
{
    RECT rect;
    gW.hDC = GetDC(hWnd);

    if (!bSetupPixelFormat(gW.hDC)) {
        MessageBoxW(NULL, L"bSetupPixelFormat failed!", NULL, MB_OK);
    }
    gW.hRC = wglCreateContext(gW.hDC);
    wglMakeCurrent(gW.hDC, gW.hRC);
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

    const bool isCurrentResult = result->generation == g_activeScanGeneration && !result->canceled;
    if (!isCurrentResult) {
        return;
    }

    CloseScanThreadHandle();
    gScanning = false;
    g_activeCancelFlag.reset();
    PublishScanResult(*result);

    RECT rect;

    GetClientRect(hWnd, &rect);
    resize(0, 0, rect.right, rect.bottom);

    drawScene();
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

    g_foundDirectory = 0;
    // cerco nella lista distanza e angolo
    if (RadialLayout::FindByPolar(*g_currentDirectory, sqrt(nX * nX + nY * nY), nAngle, &icFound) >= 0) {
        gluUnProject(0., 30., 0.0f, mw, mp, vw, &nX, &nY, &Dummy);

        g_foundDirectory = icFound;

        drawScene();
    } else {
        /*	char sbuffer[2000];
        sprintf(sbuffer,"%f %f nAngle %f %s ",nX,nY,nAngle," ok");
        SendMessage(gW.hStatusWnd, SB_SETTEXT, (WPARAM) 0,(LPARAM) sbuffer);*/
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

    if (!gW.commandLine.empty()) {
        const std::string commandLine = W2U(gW.commandLine);
        glPrintCentered(1.0f, commandLine.c_str());
    }
    if (!g_scanStatus.empty()) {
        const std::string scanStatus = W2U(g_scanStatus);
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

    if (!gScanning) {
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
        if (!gScanning) {
            manage_WM_LBUTTONDOWN(hWnd, wParam, lParam);
        }

        if (!gScanning) {
            if (g_foundDirectory) {
                const std::wstring directory = g_foundDirectory->FullPath();
                ShellExecuteW(hWnd, L"explore", directory.c_str(), NULL, NULL, SW_SHOWNORMAL);
            }
        }
        break;

    case WM_PAINT:
        BeginPaint(hWnd, &ps);
        if (!gbCreate) {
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
        if (gScanning && !gbCreate) {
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
        if (gW.hRC) {
            wglDeleteContext(gW.hRC);
        }
        if (gW.hDC) {
            ReleaseDC(hWnd, gW.hDC);
        }
        gW.hRC = 0;
        gW.hDC = 0;

        DestroyWindow(hWnd);
        break;

    case WM_DESTROY:
        StopActiveWatcher();
        SupersedeActiveScan();
        KillFont();
        if (gW.hRC) {
            wglDeleteContext(gW.hRC);
        }
        if (gW.hDC) {
            ReleaseDC(hWnd, gW.hDC);
        }

        PostQuitMessage(0);
        break;

        /*case WM_LBUTTONDOWN:
        manage_WM_LBUTTONDOWN(hWnd,wParam, lParam);

        break;*/

    case WM_LBUTTONDBLCLK:
        if (!gScanning) {
            manage_WM_LBUTTONDOWN(hWnd, wParam, lParam);

            if (g_foundDirectory && g_foundDirectory->Step() != 1) {
                g_currentDirectory = g_foundDirectory;
            } else if (g_foundDirectory && g_foundDirectory->Step() == 1) {
                g_currentDirectory = RootDirectory();
            }

            g_foundDirectory = NULL;

            drawScene();
        }

        break;

    case WM_MOUSEMOVE:
        if (!gScanning) {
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
                DirectoryNode* targetDirectory = g_foundDirectory ? g_foundDirectory : g_currentDirectory;
                if (targetDirectory) {
                    StartSubtreeScanFromPath(targetDirectory->FullPath());
                }
                break;
            }
            break;

        case 'D':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_foundDirectory ? g_foundDirectory : g_currentDirectory;
                if (targetDirectory) {
                    if (!MarkNearestDirectoryDirtyFromPath(targetDirectory->FullPath())) {
                        MarkDirectoryDirectDirty(targetDirectory);
                    }
                    g_scanStatus = L"Marked cached directory stale.";
                    DebugValidateTreeState(L"debug mark dirty");
                    drawScene();
                }
                break;
            }
            break;

        case 'C':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_foundDirectory ? g_foundDirectory : g_currentDirectory;
                if (targetDirectory) {
                    ClearDirtySubtree(targetDirectory);
                    g_scanStatus = L"Cleared cached stale state.";
                    drawScene();
                }
                break;
            }
            break;

        case VK_DELETE:
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_foundDirectory ? g_foundDirectory : g_currentDirectory;
                if (targetDirectory) {
                    ApplyKnownDirectoryDeleteFromPath(targetDirectory->FullPath());
                }
                break;
            }
            break;
#endif

        default:
            if (!gScanning) {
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
        g_projectionWidth = 6.0 * aspect;
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluOrtho2D(-3.0 * aspect, 3.0 * aspect, -3.0, 3.0);
    } else {
        aspect = (GLfloat)height / width;
        g_projectionWidth = 6.0;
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
        g_directoryScanner.Scan(*result->root, scanPath, displayName, request->cancelFlag.get());
        if (request->cancelFlag && request->cancelFlag->load()) {
            result->canceled = true;
            result->root.reset();
        }
    }

    ScanResult* postedResult = result.release();
    if (!PostMessage(gW.hWnd, WM_COMPLETE, 0, reinterpret_cast<LPARAM>(postedResult))) {
        delete postedResult;
    }

    return 0;
}

DWORD WINAPI deleteObjects()
{
    if (g_currentDirectory) {
        g_currentDirectory->ClearChildren();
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
    if (!g_currentDirectory) {
        g_currentDirectory = rootDirectory;
    }
    if (!g_currentDirectory) {
        return;
    }

    glClearColor(1, 1, 1, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glPushMatrix();
    //
    glTranslated(0.0, 0.0, -0.9);

    RadialLayout::Paint(*g_currentDirectory, g_radialRenderer, 360.0f, 0, 1, 0, false);
    // todo fix this double call and use vertex buffer

    glPopMatrix();

    if (g_foundDirectory) {

        g_radialRenderer.Repaint(*g_foundDirectory, true);

        const std::string status = W2U(CurrentStatusText());

        if (g_currentDirectory != rootDirectory) {
            g_radialRenderer.StatusMessage(*g_foundDirectory, status.c_str(), "UP");
        } else {
            g_radialRenderer.StatusMessage(*g_foundDirectory, status.c_str(), " ");
        }
    } else {

        const std::string status = W2U(CurrentStatusText());

        g_radialRenderer.StatusMessage(*g_currentDirectory, status.c_str(), " ");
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

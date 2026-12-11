#include "ScanWorker.h"
#include "PathUtils.h"
#include <chrono>
#include <ctime>

namespace {
void PostScanResult(const ScanRequest& request, std::unique_ptr<ScanResult> result)
{
    std::lock_guard<std::mutex> lock(*request.deliveryLock);
    if (!request.cancelFlag->load() &&
        PostMessage(request.notifyWindow, WM_COMPLETE, 0, reinterpret_cast<LPARAM>(result.get()))) result.release();
}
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

DWORD WINAPI RunScanWorker(LPVOID lpParam)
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


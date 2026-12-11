#include "../DirectoryModel.h"
#include "../RefreshScheduler.h"
#include "../ScanCoordinator.h"
#include <cassert>

namespace {
ULONGLONG tick = 100;
ULONGLONG WINAPI Clock() { return tick; }
DWORD WINAPI Finish(LPVOID arg)
{
    delete static_cast<ScanRequest*>(arg);
    return 0;
}
}

int main()
{
    ScanCoordinator scans;
    ScanResult old{};
    old.generation = 1;
    assert(scans.Start(std::make_unique<ScanRequest>(), Finish));
    assert(scans.IsCurrentResult(old));
    assert(scans.Start(std::make_unique<ScanRequest>(), Finish));
    assert(!scans.IsCurrentResult(old));
    ScanResult live{};
    live.generation = 2;
    assert(scans.IsCurrentResult(live));
    scans.Shutdown();
    assert(!scans.IsCurrentResult(live));

    DirectoryModel model;
    RefreshScheduler scheduler(Clock);
    WatcherEventBatch batch{};
    batch.overflow = true;
    scheduler.AccountWatcherBatch(batch, nullptr);
    scheduler.MarkUncertainDirty();
    int calls = 0;
    std::wstring status;
    auto fire = [&] {
        return scheduler.HandleTimer(nullptr, false, model.Root(),
            [](const std::wstring&) -> DirectoryNode* { return nullptr; },
            [&](DirectoryNode* target) { ++calls; return target == model.Root(); }, status);
    };
    assert(fire() == RefreshSchedulerTimerResult::None);
    tick += 100000;
    assert(fire() == RefreshSchedulerTimerResult::Redraw && calls == 1);
    scheduler.Reset(nullptr);
    assert(fire() == RefreshSchedulerTimerResult::None && calls == 1);
}

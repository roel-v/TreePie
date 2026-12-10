#pragma once
#include "SnapshotStore.h"
#include "DirectoryModel.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

struct SnapshotWrite {
    CacheIdentity identity;
    INT64 token = 0;
    INT64 captureTime = 0;
    std::vector<SnapshotRow> rows;
    std::unique_ptr<DirectoryNode> retiredRoot;
    DirectoryModel::PathIndex retiredIndex;
};

// The window submits only accepted results. The writer owns every queued row.
class SnapshotWriter {
public:
    void Submit(SnapshotWrite work);
    ~SnapshotWriter();

private:
    void Run();
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<SnapshotWrite> pending_;
    bool stopping_ = false;
    std::thread thread_;
};

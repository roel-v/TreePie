#pragma once
#include "SnapshotStore.h"
#include "DirectoryModel.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <variant>

struct RetiredTree {
    std::unique_ptr<DirectoryNode> root;
    DirectoryModel::PathIndex index;
    std::vector<SnapshotRow> discardedRows;
    bool Empty() const { return !root && index.empty() && discardedRows.empty(); }
};

// Save and touch are database operations. Retirement only transfers destruction to the worker.
class SnapshotWriter {
public:
    void Save(SnapshotCapture capture, RetiredTree retired = {});
    void Touch(SnapshotAccess access, RetiredTree retired = {});
    void Retire(RetiredTree retired);
    ~SnapshotWriter();

private:
    struct PendingSave {
        SnapshotCapture capture;
        bool superseded = false;
    };
    using Work = std::variant<PendingSave, SnapshotAccess, RetiredTree>;
    void Enqueue(Work work, RetiredTree* retired = nullptr);
    void Run();
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Work> pending_;
    bool stopping_ = false;
    std::thread thread_;
};

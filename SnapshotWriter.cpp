#include "SnapshotWriter.h"
#include <algorithm>

void SnapshotWriter::Submit(SnapshotWrite work)
{
    if (!work.token && !work.retiredRoot) {
        return;
    }
    std::lock_guard<std::mutex> guard(mutex_);
    if (!work.rows.empty()) {
        auto stale = std::find_if(pending_.begin(), pending_.end(), [&](const SnapshotWrite& item) {
            return item.token && !item.rows.empty() && item.identity.volumePath == work.identity.volumePath;
        });
        // Keep disposal of a superseded capture and tree off the window thread.
        if (stale != pending_.end()) {
            stale->token = 0;
        }
    }
    pending_.push_back(std::move(work));
    if (!thread_.joinable()) {
        thread_ = std::thread(&SnapshotWriter::Run, this);
    }
    changed_.notify_one();
}

void SnapshotWriter::Run()
{
    for (;;) {
        SnapshotWrite work;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            changed_.wait(lock, [&] { return stopping_ || !pending_.empty(); });
            if (pending_.empty()) {
                return;
            }
            work = std::move(pending_.front());
            pending_.pop_front();
        }
        work.retiredIndex.clear();
        work.retiredRoot.reset();
        if (!work.token) {
            continue;
        }
        SnapshotStore store(work.identity.directory);
        if (work.rows.empty()) {
            store.Touch(work.token);
        } else {
            store.Save(work.identity.volumePath, work.token, work.captureTime, work.rows);
        }
    }
}

SnapshotWriter::~SnapshotWriter()
{
    {
        std::lock_guard<std::mutex> guard(mutex_);
        stopping_ = true;
        changed_.notify_one();
    }
    if (thread_.joinable()) {
        thread_.join();
    }
}

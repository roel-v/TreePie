#include "SnapshotWriter.h"

void SnapshotWriter::Save(SnapshotCapture capture, RetiredTree retired)
{
    Enqueue(PendingSave{std::move(capture)}, &retired);
}

void SnapshotWriter::Touch(SnapshotAccess access, RetiredTree retired)
{
    Enqueue(std::move(access), &retired);
}

void SnapshotWriter::Retire(RetiredTree retired)
{
    if (!retired.Empty()) Enqueue(std::move(retired));
}

void SnapshotWriter::Enqueue(Work work, RetiredTree* retired)
{
    std::lock_guard<std::mutex> guard(mutex_);
    if (auto* incoming = std::get_if<PendingSave>(&work)) {
        const auto& capture = incoming->capture;
        for (auto& queued : pending_) {
            auto* prior = std::get_if<PendingSave>(&queued);
            if (!prior || prior->superseded ||
                prior->capture.identity.volumePath != capture.identity.volumePath ||
                prior->capture.identity.directory != capture.identity.directory) continue;
            // Keep the newest token even if producers deliver two captures out of order.
            if (prior->capture.token < capture.token) prior->superseded = true;
            else incoming->superseded = true;
            break;
        }
    }
    // Both tasks from one publication share a lock acquisition and wake-up.
    if (retired && !retired->Empty()) pending_.emplace_back(std::move(*retired));
    pending_.push_back(std::move(work));
    if (!thread_.joinable()) thread_ = std::thread(&SnapshotWriter::Run, this);
    changed_.notify_one();
}

void SnapshotWriter::Run()
{
    for (;;) {
        Work work = RetiredTree{};
        {
            std::unique_lock<std::mutex> lock(mutex_);
            changed_.wait(lock, [&] { return stopping_ || !pending_.empty(); });
            if (pending_.empty()) return;
            work = std::move(pending_.front());
            pending_.pop_front();
        }
        if (auto* save = std::get_if<PendingSave>(&work); save && !save->superseded) {
            const auto& capture = save->capture;
            SnapshotStore(capture.identity.directory).Save(capture.identity.volumePath, capture.token,
                                                           capture.captureTime, capture.rows);
        } else if (auto* access = std::get_if<SnapshotAccess>(&work)) {
            SnapshotStore(access->directory).Touch(access->token);
        }
        // Retired trees and discarded buffers are destroyed here, outside the queue lock.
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

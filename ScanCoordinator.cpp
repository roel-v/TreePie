#include "ScanCoordinator.h"
#include <algorithm>

ScanCoordinator::ScanCoordinator()
    : thread_(0)
    , scanning_(false)
    , activeGeneration_(0)
{
}

ScanCoordinator::~ScanCoordinator()
{
    Shutdown();
}

bool ScanCoordinator::IsScanning() const
{
    return scanning_;
}

bool ScanCoordinator::IsCurrentResult(const ScanResult& result) const
{
    return scanning_ && result.generation == activeGeneration_ && !result.canceled;
}

bool ScanCoordinator::Start(std::unique_ptr<ScanRequest> request, LPTHREAD_START_ROUTINE worker)
{
    if (!request || !worker) {
        return false;
    }

    Supersede();

    request->generation = ++activeGeneration_;
    request->cancelFlag = std::make_shared<std::atomic_bool>(false);
    activeCancelFlag_ = request->cancelFlag;
    scanning_ = true;
    progress_ = request->progress;

    DWORD threadId = 0;
    HANDLE thread = CreateThread(NULL, 0, worker, request.get(), 0, &threadId);
    if (!thread) {
        request->cancelFlag->store(true);
        activeCancelFlag_.reset();
        progress_.reset();
        scanning_ = false;
        return false;
    }

    thread_ = thread;
    request.release();
    return true;
}

void ScanCoordinator::Supersede()
{
    if (activeCancelFlag_) {
        activeCancelFlag_->store(true);
    }
    RetireWorker();
    scanning_ = false;
    activeCancelFlag_.reset();
    progress_.reset();
}

void ScanCoordinator::CompleteCurrent()
{
    RetireWorker();
    scanning_ = false;
    activeCancelFlag_.reset();
    progress_.reset();
}

void ScanCoordinator::RetireWorker()
{
    if (thread_) {
        retiring_.push_back(thread_);
        thread_ = nullptr;
    }
    retiring_.erase(std::remove_if(retiring_.begin(), retiring_.end(), [](HANDLE worker) {
        if (WaitForSingleObject(worker, 0) != WAIT_OBJECT_0) return false;
        CloseHandle(worker);
        return true;
    }), retiring_.end());
}

void ScanCoordinator::Shutdown()
{
    Supersede();
    for (HANDLE worker : retiring_) {
        WaitForSingleObject(worker, INFINITE);
        CloseHandle(worker);
    }
    retiring_.clear();
}

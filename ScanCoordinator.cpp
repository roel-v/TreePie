#include "ScanCoordinator.h"

ScanCoordinator::ScanCoordinator()
    : thread_(0)
    , scanning_(false)
    , activeGeneration_(0)
{
}

ScanCoordinator::~ScanCoordinator()
{
    Supersede();
}

bool ScanCoordinator::IsScanning() const
{
    return scanning_;
}

bool ScanCoordinator::IsCurrentResult(const ScanResult& result) const
{
    return result.generation == activeGeneration_ && !result.canceled;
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
    CloseThreadHandle();
    scanning_ = false;
    activeCancelFlag_.reset();
    progress_.reset();
}

void ScanCoordinator::CompleteCurrent()
{
    CloseThreadHandle();
    scanning_ = false;
    activeCancelFlag_.reset();
    progress_.reset();
}

void ScanCoordinator::CloseThreadHandle()
{
    if (thread_) {
        CloseHandle(thread_);
        thread_ = 0;
    }
}

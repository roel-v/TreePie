#include "TreePieApp.h"

TreePieApp::TreePieApp()
    : foundDirectory(0)
    , currentDirectory(directoryModel.Root())
    , refreshScheduler{RefreshSchedulerState::Idle, std::deque<ULONGLONG>(), std::vector<std::wstring>(),
                       0, 0, 0, false, false, std::wstring()}
    , created(false)
    , animate(false)
    , projectionWidth(6.0)
{
}

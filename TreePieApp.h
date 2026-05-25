#pragma once

#include "DirectoryModel.h"
#include "DirectoryScanner.h"
#include "OpenGLRadialRenderer.h"
#include "ScanCoordinator.h"
#include "WatchCoordinator.h"
#include "main.h"

#include <windows.h>

#include <deque>
#include <string>
#include <vector>

enum class RefreshSchedulerState {
    Idle,
    Pending,
    Refreshing,
    Cooldown,
    Suppressed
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

class TreePieApp {
public:
    TreePieApp();

    DirectoryModel directoryModel;
    DirectoryNode* foundDirectory;
    DirectoryNode* currentDirectory;
    DirectoryScanner directoryScanner;
    OpenGLRadialRenderer radialRenderer;
    ScanCoordinator scanCoordinator;
    std::wstring scanStatus;
    WatchCoordinator watchCoordinator;
    RefreshScheduler refreshScheduler;
    winmain window;
    bool created;
    bool animate;
    double projectionWidth;
};

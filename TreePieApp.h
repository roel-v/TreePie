#pragma once

#include "DirectoryModel.h"
#include "OpenGLRadialRenderer.h"
#include "RefreshScheduler.h"
#include "ScanCoordinator.h"
#include "WatchCoordinator.h"
#include "main.h"

#include <windows.h>

#include <string>

class TreePieApp {
public:
    TreePieApp();

    DirectoryModel directoryModel;
    DirectoryNode* foundDirectory;
    DirectoryNode* currentDirectory;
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

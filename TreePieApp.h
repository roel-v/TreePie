#pragma once

#include "DirectoryModel.h"
#include "DirectoryScanner.h"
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

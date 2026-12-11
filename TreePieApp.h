#pragma once

#include "DirectoryModel.h"
#include "OpenGLRadialRenderer.h"
#include "ReviewPanel.h"
#include "ScanSession.h"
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
    ReviewPanel review;
    ScanSession session;
    bool UpdateHover(LPARAM position);
    std::wstring ViewedPath() const;
    void RestorePublishedView(const std::wstring& path);
    VolumeSpace volumeSpace;
    winmain window;
    bool created;
    bool animate;
    double projectionWidth;
};

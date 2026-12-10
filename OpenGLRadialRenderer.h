#pragma once

#include "RadialLayout.h"

#include <windows.h>

class OpenGLRadialRenderer : public DirectoryRenderer {
public:
    OpenGLRadialRenderer();

    void SetWindow(HWND window);
    void StatusMessage(DirectoryNode& node, const char* message, const char* centerMessage);
    void DrawSector(DirectoryNode& node, double startAngle, double sweepAngle, double startRadius, double radius,
                    bool lit);
    double Repaint(DirectoryNode& node, bool lit);

private:
    HWND window_;
};

#pragma once

#include "RadialLayout.h"

class OpenGLRadialRenderer : public DirectoryRenderer {
public:
    void StatusMessage(DirectoryNode& node, const char* message, const char* centerMessage);
    void DrawSector(DirectoryNode& node, double startAngle, double sweepAngle, double startRadius, double radius,
                    bool lit);
    double Repaint(DirectoryNode& node, bool lit);
};

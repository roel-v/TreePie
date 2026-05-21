#pragma once

#include <windows.h>

class DirectoryNode;

class DirectoryRenderer {
public:
    virtual ~DirectoryRenderer()
    {
    }
    virtual void DrawSector(DirectoryNode& node, double startAngle, double sweepAngle, double startRadius,
                            double radius, bool lit) = 0;
};

class RadialLayout {
public:
    static double Paint(DirectoryNode& node, DirectoryRenderer& renderer, double sweepAngle, double startAngle,
                        int step, INT64 parentSize, bool lit);
    static double Repaint(DirectoryNode& node, DirectoryRenderer& renderer, bool lit);
    static int FindByPolar(DirectoryNode& node, double radius, double angle, DirectoryNode** found);

private:
    static void GetRangeFromStep(int step, double& startRadius, double& radius);
};

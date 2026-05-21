#include "RadialLayout.h"

#include "DirectoryNode.h"

#include <math.h>

namespace {
const double kRadius = 0.4;
}

double RadialLayout::Paint(DirectoryNode& node, DirectoryRenderer& renderer, double sweepAngle, double startAngle,
                           int step, INT64 parentSize, bool lit)
{
    if (step != 1) {
        if (parentSize == 0) {
            sweepAngle = 0.0;
        } else {
            sweepAngle = static_cast<double>(node.Size()) * sweepAngle / parentSize;
        }
    }

    node.SetLayout(startAngle, sweepAngle, step);

    double startRadius;
    double radius;
    GetRangeFromStep(step, startRadius, radius);

    if (fabs(sweepAngle) > 0.1) {
        renderer.DrawSector(node, startAngle, sweepAngle, startRadius, radius, lit);
    }

    const int childStep = step + 1;
    double childStartAngle = startAngle;
    for (size_t index = 0; index < node.ChildCount(); ++index) {
        childStartAngle +=
            Paint(*node.ChildAt(index), renderer, sweepAngle, childStartAngle, childStep, node.Size(), lit);
    }

    return sweepAngle;
}

double RadialLayout::Repaint(DirectoryNode& node, DirectoryRenderer& renderer, bool lit)
{
    return Paint(node, renderer, node.SweepAngle(), node.StartAngle(), node.Step(), node.Size(), lit);
}

int RadialLayout::FindByPolar(DirectoryNode& node, double radius, double angle, DirectoryNode** found)
{
    if ((angle < node.StartAngle()) || (angle > node.StartAngle() + node.SweepAngle())) {
        return -1;
    }

    double startRadius;
    double endRadius;
    GetRangeFromStep(node.Step(), startRadius, endRadius);
    if ((radius >= startRadius) && (radius <= endRadius)) {
        *found = &node;
        return 1;
    }

    for (size_t index = 0; index < node.ChildCount(); ++index) {
        if (FindByPolar(*node.ChildAt(index), radius, angle, found) > 0) {
            return 1;
        }
    }

    return -2;
}

void RadialLayout::GetRangeFromStep(int step, double& startRadius, double& radius)
{
    startRadius = 0.0;
    radius = 0.0;
    for (int j = 1; j < step; j++) {
        startRadius += (1 / pow(1.1, j));
    }

    startRadius = startRadius * kRadius;
    radius = startRadius + (1 / pow(1.1, step)) * kRadius;
}

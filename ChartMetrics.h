#pragma once

#include <algorithm>

namespace ChartMetrics {
constexpr double hubRadius = 0.76;
constexpr double outerRadius = 2.45;
constexpr int inspectorHeight = 48;
constexpr int parentWidth = 96;
constexpr int parentHeight = 28;

inline double PixelsPerUnit(int width, int height)
{
    const double verticalRoom = (std::max)(1.0, height * 0.5 - inspectorHeight - 4);
    return (std::min)((std::min)(width, height) / 6.0, verticalRoom / outerRadius);
}
}

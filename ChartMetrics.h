#pragma once

#include <algorithm>
#include <cmath>

namespace ChartMetrics {
constexpr double hubRadius = 0.76;
constexpr double outerRadius = 2.45;
constexpr int inspectorHeight = 48;
constexpr int watchWidth = 104;
constexpr int watchHeight = 24;
constexpr int parentWidth = 96;
constexpr int parentHeight = 28;

constexpr int reviewRightMargin = 8;
constexpr int reviewBottomMargin = inspectorHeight + 6;
constexpr int reviewRowLimit = 3;

inline int ReviewWidth(int width)
{
    return (std::min)((std::clamp)(width / 4, 180, 288), (std::max)(1, width / 2 - 20));
}

inline int ReviewHeight(int height, int rows)
{
    return (std::min)((std::max)(1, height - reviewBottomMargin),
                      52 + 20 * (std::min)(rows, reviewRowLimit));
}

inline double PixelsPerUnit(int width, int height, bool reviewing = false)
{
    const double verticalRoom = (std::max)(1.0, height * 0.5 - inspectorHeight - 4);
    const double scale = (std::min)((std::min)(width, height) / 6.0, verticalRoom / outerRadius);
    if (!reviewing) return scale;
    // Fit the outer ring and its nine-pixel glow to the nearest point of the
    // largest panel. Adding another row then leaves the chart and hit targets steady.
    const double dx = (std::max)(0.0, width * .5 - reviewRightMargin - ReviewWidth(width));
    const double dy = (std::max)(0.0, height * .5 - reviewBottomMargin - ReviewHeight(height, reviewRowLimit));
    return (std::min)(scale, (std::max)(1.0, std::hypot(dx, dy) - 12) / outerRadius);
}
}

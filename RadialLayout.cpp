#include "ChartMetrics.h"
#include "RadialLayout.h"

#include "DirectoryNode.h"

#include <algorithm>
#include <cmath>

void RadialLayout::Build(DirectoryNode& root)
{
    sectors_.clear();
    rings_.clear();
    AddSector(root, 0.0, 360.0, 0);
    // Lay out the visible levels between the centre label and the inspector.
    const double hub = ChartMetrics::hubRadius;
    const double span = ChartMetrics::outerRadius - hub;
    const double total = 1.0 - std::pow(0.82, static_cast<double>(rings_.size() - 1));
    double inner = 0;
    for (size_t depth = 0; depth < rings_.size(); ++depth) {
        const double outer = depth ? hub + span * (1.0 - std::pow(0.82, static_cast<double>(depth))) / total : hub;
        for (auto index : rings_[depth]) {
            sectors_[index].innerRadius = inner;
            sectors_[index].outerRadius = outer;
        }
        inner = outer;
    }
}

void RadialLayout::AddSector(DirectoryNode& node, double start, double sweep, size_t depth)
{
    const size_t index = sectors_.size();
    if (depth == rings_.size()) {
        rings_.emplace_back();
    }
    node.SetLayout(start, sweep, static_cast<int>(depth + 1));
    rings_[depth].push_back(index);
    sectors_.push_back({&node, start, sweep, 0, 0, 0});

    double childStart = start;
    for (size_t i = 0; i < node.ChildCount() && node.Size() > 0; ++i) {
        DirectoryNode& child = *node.ChildAt(i);
        const double childSweep = sweep * static_cast<double>(child.Size()) / node.Size();
        if (childSweep > 0.1) {
            AddSector(child, childStart, childSweep, depth + 1);
        }
        childStart += childSweep;
    }
    sectors_[index].subtreeEnd = sectors_.size();
}

DirectoryNode* RadialLayout::HitTest(double radius, double angle) const
{
    for (const auto& ring : rings_) {
        if (radius > sectors_[ring.front()].outerRadius) {
            continue;
        }
        auto hit = std::lower_bound(ring.begin(), ring.end(), angle, [&](size_t i, double a) {
            return sectors_[i].startAngle + sectors_[i].sweepAngle < a;
        });
        if (hit != ring.end() && sectors_[*hit].startAngle <= angle) {
            return sectors_[*hit].node;
        }
        break;
    }
    return nullptr;
}

size_t RadialLayout::IndexOf(const DirectoryNode& node) const
{
    const size_t depth = static_cast<size_t>(node.Step() - 1);
    if (depth < rings_.size()) {
        const auto& ring = rings_[depth];
        auto it = std::lower_bound(ring.begin(), ring.end(), node.StartAngle(),
                                   [&](size_t i, double a) { return sectors_[i].startAngle < a; });
        if (it != ring.end() && sectors_[*it].node == &node) {
            return *it;
        }
    }
    return sectors_.size();
}

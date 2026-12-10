#pragma once

#include <vector>

class DirectoryNode;

class RadialLayout {
public:
    struct Sector {
        DirectoryNode* node;
        double startAngle;
        double sweepAngle;
        double innerRadius;
        double outerRadius;
        size_t subtreeEnd;
    };

    void Build(DirectoryNode& root);
    const std::vector<Sector>& Sectors() const { return sectors_; }
    DirectoryNode* HitTest(double radius, double angle) const;
    size_t IndexOf(const DirectoryNode& node) const;

private:
    void AddSector(DirectoryNode& node, double start, double sweep, size_t depth);
    std::vector<Sector> sectors_; // Preorder keeps every visible subtree contiguous.
    std::vector<std::vector<size_t>> rings_; // Each ring is ordered clockwise.
};

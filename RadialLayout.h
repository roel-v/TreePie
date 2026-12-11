#pragma once

#include <vector>
#include <unordered_map>
#include <cstddef>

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
        size_t depth;
        const DirectoryNode* branch; // First-ring ancestor for the branch color.
    };

    void Build(DirectoryNode& root);
    const std::vector<Sector>& Sectors() const { return sectors_; }
    const Sector* HitTest(double radius, double angle) const;
    size_t IndexOf(const DirectoryNode& node) const;

private:
    void AddSector(DirectoryNode& node, double start, double sweep, size_t depth, const DirectoryNode* branch);
    std::unordered_map<const DirectoryNode*, size_t> byNode_;
    std::vector<Sector> sectors_; // Preorder keeps every visible subtree contiguous.
    std::vector<std::vector<size_t>> rings_; // Each ring is ordered clockwise.
};

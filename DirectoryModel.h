#pragma once

#include "DirectoryNode.h"

#include <memory>
#include <string>
#include <unordered_map>

class DirectoryModel {
public:
    DirectoryModel();

    DirectoryNode* Root() const;
    using PathIndex = std::unordered_map<std::wstring, DirectoryNode*>;
    static PathIndex BuildPathIndex(DirectoryNode& root);
    void ReplaceRoot(std::unique_ptr<DirectoryNode> root, PathIndex index);
    DirectoryNode* ReplaceSubtree(DirectoryNode& target, std::unique_ptr<DirectoryNode> replacement);
    bool RemoveSubtree(DirectoryNode& target);

    DirectoryNode* FindIndexedDirectory(const std::wstring& path) const;
    DirectoryNode* FindNearestIndexedDirectory(const std::wstring& path) const;
    bool IsInsideActiveRoot(const std::wstring& path) const;

    void MarkDirectoryDirectDirty(DirectoryNode* directory);
    bool MarkNearestDirectoryDirtyFromPath(const std::wstring& path);
    void ClearDirtySubtree(DirectoryNode* directory);
    void ClearAllDirtyState();
    void MarkRootDirectoryDirty();
    bool TreeHasDirtyState() const;

    static bool IsSameOrDescendantPath(const std::wstring& pathKey, const std::wstring& ancestorKey);
    static bool IsNodeInSubtree(DirectoryNode* node, DirectoryNode* subtreeRoot);

private:
    static void AddDirectoryToPathIndex(PathIndex& index, DirectoryNode& node);
    void UnindexSubtree(DirectoryNode& node);
    static void UpdateDirtyAncestors(DirectoryNode* parent);

    std::unique_ptr<DirectoryNode> root_;
    PathIndex pathIndex_;
};

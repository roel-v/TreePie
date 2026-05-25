#pragma once

#include "DirectoryNode.h"

#include <memory>
#include <string>
#include <unordered_map>

class DirectoryModel {
public:
    DirectoryModel();

    DirectoryNode* Root() const;
    void ReplaceRoot(std::unique_ptr<DirectoryNode> root);
    void RebuildPathIndex();

    DirectoryNode* FindIndexedDirectory(const std::wstring& path) const;
    DirectoryNode* FindNearestIndexedDirectory(const std::wstring& path) const;
    bool IsInsideActiveRoot(const std::wstring& path) const;

    void RefreshAggregateDirtyState();
    void MarkDirectoryDirectDirty(DirectoryNode* directory);
    bool MarkNearestDirectoryDirtyFromPath(const std::wstring& path);
    void ClearDirtySubtree(DirectoryNode* directory);
    void ClearAllDirtyState();
    void MarkRootDirectoryDirty();
    bool TreeHasDirtyState() const;

    static bool IsSameOrDescendantPath(const std::wstring& pathKey, const std::wstring& ancestorKey);
    static bool IsNodeInSubtree(DirectoryNode* node, DirectoryNode* subtreeRoot);

private:
    void AddDirectoryToPathIndex(DirectoryNode& node);
    static bool RecomputeAggregateDirtyState(DirectoryNode& node);

    std::unique_ptr<DirectoryNode> root_;
    std::unordered_map<std::wstring, DirectoryNode*> pathIndex_;
};

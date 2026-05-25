#include "DirectoryModel.h"

#include "PathUtils.h"

#include <filesystem>

DirectoryModel::DirectoryModel()
    : root_(new DirectoryNode())
{
}

DirectoryNode* DirectoryModel::Root() const
{
    return root_.get();
}

void DirectoryModel::ReplaceRoot(std::unique_ptr<DirectoryNode> root)
{
    root_ = std::move(root);
}

void DirectoryModel::AddDirectoryToPathIndex(DirectoryNode& node)
{
    pathIndex_[DirectoryIndexKey(node.FullPath())] = &node;

    const size_t childCount = node.ChildCount();
    for (size_t index = 0; index < childCount; ++index) {
        DirectoryNode* child = node.ChildAt(index);
        if (child) {
            AddDirectoryToPathIndex(*child);
        }
    }
}

void DirectoryModel::RebuildPathIndex()
{
    pathIndex_.clear();
    DirectoryNode* root = Root();
    if (root) {
        AddDirectoryToPathIndex(*root);
    }
}

bool DirectoryModel::IsSameOrDescendantPath(const std::wstring& pathKey, const std::wstring& ancestorKey)
{
    if (pathKey == ancestorKey) {
        return true;
    }
    if (ancestorKey.empty() || pathKey.size() <= ancestorKey.size()) {
        return false;
    }
    if (pathKey.compare(0, ancestorKey.size(), ancestorKey) != 0) {
        return false;
    }
    if (IsDirectorySeparator(ancestorKey.back())) {
        return true;
    }
    return IsDirectorySeparator(pathKey[ancestorKey.size()]);
}

bool DirectoryModel::IsInsideActiveRoot(const std::wstring& path) const
{
    DirectoryNode* root = Root();
    if (!root) {
        return false;
    }

    return IsSameOrDescendantPath(DirectoryIndexKey(path), DirectoryIndexKey(root->FullPath()));
}

DirectoryNode* DirectoryModel::FindIndexedDirectory(const std::wstring& path) const
{
    const std::unordered_map<std::wstring, DirectoryNode*>::const_iterator found =
        pathIndex_.find(DirectoryIndexKey(path));
    return found == pathIndex_.end() ? 0 : found->second;
}

DirectoryNode* DirectoryModel::FindNearestIndexedDirectory(const std::wstring& path) const
{
    std::filesystem::path candidate(NormalizeRootPath(path));
    while (!candidate.empty()) {
        const std::wstring candidatePath = NormalizeRootPath(candidate.wstring());
        if (!IsInsideActiveRoot(candidatePath)) {
            return 0;
        }

        DirectoryNode* indexedDirectory = FindIndexedDirectory(candidatePath);
        if (indexedDirectory) {
            return indexedDirectory;
        }

        const std::filesystem::path parent = candidate.parent_path();
        if (parent == candidate) {
            break;
        }
        candidate = parent;
    }

    return 0;
}

bool DirectoryModel::IsNodeInSubtree(DirectoryNode* node, DirectoryNode* subtreeRoot)
{
    for (DirectoryNode* current = node; current; current = current->Parent()) {
        if (current == subtreeRoot) {
            return true;
        }
    }

    return false;
}

bool DirectoryModel::RecomputeAggregateDirtyState(DirectoryNode& node)
{
    bool descendantDirty = false;
    const size_t childCount = node.ChildCount();
    for (size_t index = 0; index < childCount; ++index) {
        DirectoryNode* child = node.ChildAt(index);
        if (child && RecomputeAggregateDirtyState(*child)) {
            descendantDirty = true;
        }
    }

    node.SetAggregateDirty(descendantDirty);
    return node.IsDirectDirty() || descendantDirty;
}

void DirectoryModel::RefreshAggregateDirtyState()
{
    DirectoryNode* root = Root();
    if (root) {
        RecomputeAggregateDirtyState(*root);
    }
}

void DirectoryModel::MarkDirectoryDirectDirty(DirectoryNode* directory)
{
    if (!directory) {
        return;
    }

    directory->SetDirectDirty(true);
    for (DirectoryNode* ancestor = directory->Parent(); ancestor; ancestor = ancestor->Parent()) {
        ancestor->SetAggregateDirty(true);
    }
}

bool DirectoryModel::MarkNearestDirectoryDirtyFromPath(const std::wstring& path)
{
    DirectoryNode* directory = FindNearestIndexedDirectory(path);
    if (!directory) {
        return false;
    }

    MarkDirectoryDirectDirty(directory);
    return true;
}

void DirectoryModel::ClearDirtySubtree(DirectoryNode* directory)
{
    if (!directory) {
        return;
    }

    directory->ClearDirtyRecursive();
    RefreshAggregateDirtyState();
}

void DirectoryModel::ClearAllDirtyState()
{
    DirectoryNode* root = Root();
    if (root) {
        root->ClearDirtyRecursive();
    }
}

void DirectoryModel::MarkRootDirectoryDirty()
{
    MarkDirectoryDirectDirty(Root());
}

bool DirectoryModel::TreeHasDirtyState() const
{
    DirectoryNode* root = Root();
    return root && (root->IsDirectDirty() || root->IsAggregateDirty());
}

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

void DirectoryModel::SwapRoot(std::unique_ptr<DirectoryNode>& root, PathIndex& index)
{
    root_.swap(root);
    pathIndex_.swap(index);
}

DirectoryModel::PathIndex DirectoryModel::BuildPathIndex(DirectoryNode& root)
{
    PathIndex index;
    AddDirectoryToPathIndex(index, root);
    return index;
}

void DirectoryModel::AddDirectoryToPathIndex(PathIndex& pathIndex, DirectoryNode& node)
{
    pathIndex[DirectoryIndexKey(node.FullPath())] = &node;

    const size_t childCount = node.ChildCount();
    for (size_t index = 0; index < childCount; ++index) {
        DirectoryNode* child = node.ChildAt(index);
        if (child) {
            AddDirectoryToPathIndex(pathIndex, *child);
        }
    }
}

void DirectoryModel::UnindexSubtree(DirectoryNode& node)
{
    pathIndex_.erase(DirectoryIndexKey(node.FullPath()));
    for (size_t i = 0; i < node.ChildCount(); ++i) {
        UnindexSubtree(*node.ChildAt(i));
    }
}

namespace {
void ApplySizeChange(DirectoryNode* parent, INT64 delta)
{
    parent->PropagateSizeDelta(delta);
    for (; parent; parent = parent->Parent()) parent->SortChildrenBySize();
}
}

DirectoryNode* DirectoryModel::ReplaceSubtree(DirectoryNode& target, std::unique_ptr<DirectoryNode> replacement)
{
    DirectoryNode* parent = target.Parent();
    if (!parent || !replacement) {
        return nullptr;
    }
    const auto oldSize = target.Size();
    UnindexSubtree(target);
    DirectoryNode* published = parent->ReplaceChild(&target, std::move(replacement));
    AddDirectoryToPathIndex(pathIndex_, published ? *published : target);
    UpdateDirtyAncestors(parent);
    if (published) ApplySizeChange(parent, published->Size() - oldSize);
    return published;
}

bool DirectoryModel::RemoveSubtree(DirectoryNode& target)
{
    DirectoryNode* parent = target.Parent();
    if (!parent) {
        return false;
    }
    const auto oldSize = target.Size();
    UnindexSubtree(target);
    if (!parent->RemoveChild(&target)) {
        AddDirectoryToPathIndex(pathIndex_, target);
        return false;
    }
    ApplySizeChange(parent, -oldSize);
    UpdateDirtyAncestors(parent);
    return true;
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

void DirectoryModel::UpdateDirtyAncestors(DirectoryNode* parent)
{
    for (; parent; parent = parent->Parent()) {
        bool dirty = false;
        for (size_t i = 0; i < parent->ChildCount(); ++i) {
            const DirectoryNode* child = parent->ChildAt(i);
            if (child->IsDirectDirty() || child->IsAggregateDirty()) {
                dirty = true;
                break;
            }
        }
        parent->SetAggregateDirty(dirty);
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
    UpdateDirtyAncestors(directory->Parent());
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

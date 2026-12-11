#include "../DirectoryModel.h"
#include <cassert>

int main()
{
    DirectoryModel model;
    auto root = std::make_unique<DirectoryNode>();
    root->SetName(L"D:\\fixture");
    root->SetSize(30);
    auto* other = root->AddChild();
    other->SetName(L"Other");
    other->SetSize(20);
    auto* branch = root->AddChild();
    branch->SetName(L"Projects");
    branch->SetSize(10);
    auto* child = branch->AddChild();
    child->SetName(L"Atlas");
    child->SetSize(10);
    auto* nested = child->AddChild();
    nested->SetName(L"Nested");
    const auto viewed = nested->FullPath();
    auto index = DirectoryModel::BuildPathIndex(*root);
    model.SwapRoot(root, index);
    model.MarkDirectoryDirectDirty(other);
    model.MarkDirectoryDirectDirty(child);

    auto fresh = std::make_unique<DirectoryNode>();
    fresh->SetName(L"Atlas");
    fresh->SetSize(40);
    auto* surviving = fresh->AddChild();
    surviving->SetName(L"Nested");
    auto* published = model.ReplaceSubtree(*child, std::move(fresh));
    assert(published && published->Parent() == branch);
    assert(model.Root()->ChildAt(0) == branch && model.Root()->Size() == 60);
    assert(model.FindNearestIndexedDirectory(viewed) == surviving);
    assert(!branch->IsAggregateDirty() && other->IsDirectDirty() && model.TreeHasDirtyState());
    assert(model.RemoveSubtree(*published));
    assert(model.FindIndexedDirectory(viewed) == nullptr);
    assert(model.FindNearestIndexedDirectory(viewed) == branch);
    assert(model.Root()->Size() == 20 && model.Root()->ChildAt(0) == other);
}

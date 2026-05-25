#pragma once

#include <windows.h>
#include <stddef.h>
#include <memory>
#include <string>
#include <time.h>
#include <vector>

class DirectoryNode {
public:
    DirectoryNode();
    ~DirectoryNode();

    DirectoryNode(const DirectoryNode&) = delete;
    DirectoryNode& operator=(const DirectoryNode&) = delete;
    DirectoryNode(DirectoryNode&&) = delete;
    DirectoryNode& operator=(DirectoryNode&&) = delete;

    void ClearChildren();
    DirectoryNode* AddChild();
    void RemoveLastChild();
    DirectoryNode* ReplaceChild(DirectoryNode* oldChild, std::unique_ptr<DirectoryNode> newChild);
    bool RemoveChild(DirectoryNode* child);
    void PropagateSizeDelta(INT64 delta);
    void SortChildrenBySize();

    size_t ChildCount() const;
    DirectoryNode* ChildAt(size_t index) const;
    DirectoryNode* Parent() const;

    void SetName(const std::wstring& name);
    const std::wstring& Name() const;
    std::wstring FullPath() const;

    void SetSize(INT64 size);
    INT64 Size() const;

    void SetLayout(double startAngle, double sweepAngle, int step);
    double StartAngle() const;
    double SweepAngle() const;
    int Step() const;

    void SetActivity();
    time_t ActivityTime() const;

    void SetDirectDirty(bool dirty);
    bool IsDirectDirty() const;
    void SetAggregateDirty(bool dirty);
    bool IsAggregateDirty() const;
    void ClearDirtyRecursive();

private:
    std::vector<std::unique_ptr<DirectoryNode>> children_;
    DirectoryNode* parent_;
    std::wstring name_;
    INT64 size_;
    double startAngle_;
    double sweepAngle_;
    int step_;
    time_t activityTime_;
    bool directDirty_;
    bool aggregateDirty_;
};

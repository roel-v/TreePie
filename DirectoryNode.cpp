#include "DirectoryNode.h"

#include <algorithm>
#include <memory>
#include <utility>

DirectoryNode::DirectoryNode()
    : parent_(0), size_(0), startAngle_(0.0), sweepAngle_(360.0), step_(1), activityTime_(0),
      directDirty_(false), aggregateDirty_(false)
{
}

DirectoryNode::~DirectoryNode()
{
    ClearChildren();
}

void DirectoryNode::ClearChildren()
{
    children_.clear();
    size_ = 0;
    aggregateDirty_ = false;
}

DirectoryNode* DirectoryNode::AddChild()
{
    std::unique_ptr<DirectoryNode> newChild(new DirectoryNode());
    newChild->parent_ = this;
    DirectoryNode* child = newChild.get();
    children_.push_back(std::move(newChild));
    return child;
}

void DirectoryNode::RemoveLastChild()
{
    if (!children_.empty()) {
        children_.pop_back();
    }
}

DirectoryNode* DirectoryNode::ReplaceChild(DirectoryNode* oldChild, std::unique_ptr<DirectoryNode> newChild)
{
    if (!oldChild || !newChild) {
        return 0;
    }

    for (std::vector<std::unique_ptr<DirectoryNode>>::iterator child = children_.begin(); child != children_.end();
         ++child) {
        if (child->get() == oldChild) {
            newChild->parent_ = this;
            DirectoryNode* replacement = newChild.get();
            *child = std::move(newChild);
            return replacement;
        }
    }

    return 0;
}

bool DirectoryNode::RemoveChild(DirectoryNode* child)
{
    if (!child) {
        return false;
    }

    for (std::vector<std::unique_ptr<DirectoryNode>>::iterator current = children_.begin(); current != children_.end();
         ++current) {
        if (current->get() == child) {
            children_.erase(current);
            return true;
        }
    }

    return false;
}

void DirectoryNode::PropagateSizeDelta(INT64 delta)
{
    size_ += delta;
    if (parent_) {
        parent_->PropagateSizeDelta(delta);
    }
}

namespace {
bool LargerDirectoryFirst(const std::unique_ptr<DirectoryNode>& left, const std::unique_ptr<DirectoryNode>& right)
{
    return left->Size() > right->Size();
}
} // namespace

void DirectoryNode::SortChildrenBySize()
{
    if (children_.size() > 1) {
        std::sort(children_.begin(), children_.end(), LargerDirectoryFirst);
    }
}

size_t DirectoryNode::ChildCount() const
{
    return children_.size();
}

DirectoryNode* DirectoryNode::ChildAt(size_t index) const
{
    return children_[index].get();
}

DirectoryNode* DirectoryNode::Parent() const
{
    return parent_;
}

void DirectoryNode::SetName(const std::wstring& name)
{
    name_ = name;
}

const std::wstring& DirectoryNode::Name() const
{
    return name_;
}

std::wstring DirectoryNode::FullPath() const
{
    if (!parent_) {
        return name_;
    }

    std::wstring path = parent_->FullPath();
    if (!path.empty() && path.back() != L'\\' && path.back() != L'/') {
        path.push_back(L'\\');
    }
    path += name_;
    return path;
}

void DirectoryNode::SetSize(INT64 size)
{
    size_ = size;
}

INT64 DirectoryNode::Size() const
{
    return size_;
}

void DirectoryNode::SetLayout(double startAngle, double sweepAngle, int step)
{
    startAngle_ = startAngle;
    sweepAngle_ = sweepAngle;
    step_ = step;
}

double DirectoryNode::StartAngle() const
{
    return startAngle_;
}

double DirectoryNode::SweepAngle() const
{
    return sweepAngle_;
}

int DirectoryNode::Step() const
{
    return step_;
}

void DirectoryNode::SetActivity()
{
    activityTime_ = time(0);
}

time_t DirectoryNode::ActivityTime() const
{
    return activityTime_;
}

void DirectoryNode::SetDirectDirty(bool dirty)
{
    directDirty_ = dirty;
}

bool DirectoryNode::IsDirectDirty() const
{
    return directDirty_;
}

void DirectoryNode::SetAggregateDirty(bool dirty)
{
    aggregateDirty_ = dirty;
}

bool DirectoryNode::IsAggregateDirty() const
{
    return aggregateDirty_;
}

void DirectoryNode::ClearDirtyRecursive()
{
    directDirty_ = false;
    aggregateDirty_ = false;

    const size_t childCount = ChildCount();
    for (size_t index = 0; index < childCount; ++index) {
        DirectoryNode* child = ChildAt(index);
        if (child) {
            child->ClearDirtyRecursive();
        }
    }
}

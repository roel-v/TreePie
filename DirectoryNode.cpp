#include "DirectoryNode.h"

#include <algorithm>
#include <memory>
#include <utility>

DirectoryNode::DirectoryNode() : size_(0), startAngle_(0.0), sweepAngle_(360.0), step_(1), activityTime_(0)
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
}

DirectoryNode* DirectoryNode::AddChild()
{
    std::unique_ptr<DirectoryNode> newChild(new DirectoryNode());
    DirectoryNode* child = newChild.get();
    children_.push_back(std::move(newChild));
    return child;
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

void DirectoryNode::SetName(const std::string& name)
{
    name_ = name;
}

const char* DirectoryNode::GetName() const
{
    return name_.c_str();
}

const std::string& DirectoryNode::Name() const
{
    return name_;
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

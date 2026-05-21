#include "DirectoryNode.h"

#include <stdlib.h>

DirectoryNode::DirectoryNode()
    : children_(0), childCount_(0), childCapacity_(0), size_(0), startAngle_(0.0), sweepAngle_(360.0), step_(1),
      activityTime_(0) {
    name_[0] = '\0';
}

DirectoryNode::~DirectoryNode() {
    ClearChildren();
}

void DirectoryNode::ClearChildren() {
    for (size_t index = 0; index < childCount_; ++index) {
        delete children_[index];
    }
    free(children_);
    children_ = 0;
    childCount_ = 0;
    childCapacity_ = 0;
    size_ = 0;
}

DirectoryNode* DirectoryNode::AddChild() {
    if (childCount_ == childCapacity_) {
        const size_t newCapacity = childCapacity_ == 0 ? 8 : childCapacity_ * 2;
        DirectoryNode** newChildren =
            static_cast<DirectoryNode**>(realloc(children_, sizeof(DirectoryNode*) * newCapacity));
        if (!newChildren) {
            return 0;
        }

        children_ = newChildren;
        childCapacity_ = newCapacity;
    }

    DirectoryNode* child = new DirectoryNode();
    children_[childCount_++] = child;
    return child;
}

namespace {
int LargerDirectoryFirst(const void* left, const void* right) {
    const DirectoryNode* leftNode = *static_cast<DirectoryNode* const*>(left);
    const DirectoryNode* rightNode = *static_cast<DirectoryNode* const*>(right);

    if (leftNode->Size() < rightNode->Size()) {
        return 1;
    }
    if (leftNode->Size() > rightNode->Size()) {
        return -1;
    }
    return 0;
}
} // namespace

void DirectoryNode::SortChildrenBySize() {
    if (childCount_ > 1) {
        qsort(children_, childCount_, sizeof(DirectoryNode*), LargerDirectoryFirst);
    }
}

size_t DirectoryNode::ChildCount() const {
    return childCount_;
}

DirectoryNode* DirectoryNode::ChildAt(size_t index) const {
    return children_[index];
}

void DirectoryNode::SetName(LPCSTR name) {
    lstrcpyn(name_, name ? name : "", ARRAYSIZE(name_));
}

char* DirectoryNode::GetName() {
    return name_;
}

const char* DirectoryNode::GetName() const {
    return name_;
}

void DirectoryNode::SetSize(INT64 size) {
    size_ = size;
}

INT64 DirectoryNode::Size() const {
    return size_;
}

void DirectoryNode::SetLayout(double startAngle, double sweepAngle, int step) {
    startAngle_ = startAngle;
    sweepAngle_ = sweepAngle;
    step_ = step;
}

double DirectoryNode::StartAngle() const {
    return startAngle_;
}

double DirectoryNode::SweepAngle() const {
    return sweepAngle_;
}

int DirectoryNode::Step() const {
    return step_;
}

void DirectoryNode::SetActivity() {
    activityTime_ = time(0);
}

time_t DirectoryNode::ActivityTime() const {
    return activityTime_;
}

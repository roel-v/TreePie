#pragma once

#include <windows.h>
#include <stddef.h>
#include <string>
#include <time.h>

class DirectoryNode {
public:
    DirectoryNode();
    ~DirectoryNode();

    DirectoryNode(const DirectoryNode&) = delete;
    DirectoryNode& operator=(const DirectoryNode&) = delete;

    void ClearChildren();
    DirectoryNode* AddChild();
    void SortChildrenBySize();

    size_t ChildCount() const;
    DirectoryNode* ChildAt(size_t index) const;

    void SetName(const std::string& name);
    const char* GetName() const;
    const std::string& Name() const;

    void SetSize(INT64 size);
    INT64 Size() const;

    void SetLayout(double startAngle, double sweepAngle, int step);
    double StartAngle() const;
    double SweepAngle() const;
    int Step() const;

    void SetActivity();
    time_t ActivityTime() const;

private:
    DirectoryNode** children_;
    size_t childCount_;
    size_t childCapacity_;
    std::string name_;
    INT64 size_;
    double startAngle_;
    double sweepAngle_;
    int step_;
    time_t activityTime_;
};

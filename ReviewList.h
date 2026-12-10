#pragma once

#include <string>
#include <vector>

class ReviewList {
public:
    struct Row {
        std::wstring path;
        std::wstring key;
        std::string label;
        bool included;
    };

    void Toggle(const std::wstring& path);
    std::wstring ClipboardText() const;
    const std::vector<Row>& Rows() const { return rows_; }

private:
    // Each inclusion is immediately followed by its exclusions.
    std::vector<Row> rows_;
};
